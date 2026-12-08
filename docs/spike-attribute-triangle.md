# Spike: triángulo de atributos en el daño real (mod "rebalance")

Estado: investigación de solo lectura (2026-12-08, rama `feat/hd-ui`). Nada aplicado ni compilado.
Fuentes: `dw3_decomp/src/battle/battle_mode/damage.c`, `tech_effects.c`, `counterattack.c`, `item.c`,
`normal_battle/techs.c`; datos: `assets/mods/species/00-base/species.json`, `docs/data/tables.json` (workspace),
`data/files/0463.bin` (tabla de batalla EU del disco del usuario). Script de conteo: Python de solo lectura en el scratchpad.

## 1. Dónde está la cadena de multiplicadores

Todo el daño de técnicas pasa por la tabla de punteros `FIGHTSTG_battleFuncs` (`battle_mode/battle.c:27-28`).
`BattleFuncs.stats[0]` es siempre el **atacante** y `stats[1]` el **defensor** (`computeStats` los ordena según `side`).

| Caso | Entrada | Cadena |
|---|---|---|
| Físico (partner y enemigo) | `tech_effects.c:425` → `FIGHTSTG_computeDamage` (`damage.c:89`) | ATK/DEF (enemigo × strength/16) → `FIGHTSTG_adjustDamage` (`damage.c:35`): boost de elemento del combate → ×1,5 familia (`:45`, o por armas `:50`) → damageBonus (`:55`) → elemento vs resist → triple golpe ×0,4 → crítico (`:65`) → damageCut → tope 5× (`:75`) → 9999 |
| Mágico | `tech_effects.c:471` → `FIGHTSTG_computeMagicDamage` (`damage.c:122`) | poder × espíritu (½-2×) → boost → elemento vs resist (`:160`, curva por tramos) → ×1,5 familia (`:170`) → crítico (`:172`) → damageCut → tope 5× (`:181`) → 9999 |
| Doble magia | `tech_effects.c:320` (técnicas 0x1B9/0x1BA) | igual que mágico |
| Fin de batalla / físico de respaldo | `tech_effects.c:343` | igual que físico |
| Técnica en pareja (pair) | `switch_in_menu.c:160` pone `task->tech = pairTech` y entra por `FIGHTSTG_startAction` | mismo camino físico/mágico según `icon`; no hay fórmula propia |
| Contraataque (ambos lados) | `counterattack.c:162` → `FIGHTSTG_computeCounterDamage` (`damage.c:232`) | escala por effectPower/64 (/32 si `special`) → `adjustDamage` |
| Objeto ofensivo | `item.c:100` → `computeMagicDamage(0, 0x89)` | mágico con side 0 |
| Daño de evento | `normal_battle/menu.c:706` → `FIGHTSTG_getDamage` (`damage.c:196`) | % de HP máx.; sin atacante: **fuera** del triángulo |
| Topes fuera de combate normal | `WFIGHTMN_limitDamage` (`normal_battle/techs.c:321`) | se aplica **después**; los jefes con HP reservado siguen protegidos |

nameIds alcanzables dentro de `damage.c` (sin argumentos nuevos):
- partner: `GET_DIGIMON(ACTIVE_FIGHTER(0)->id)->nameId` (forma actual: sigue a la digievolución);
- enemigo: `FIGHTSTG_battleTableFunc(ACTIVE_FIGHTER(1)->id)->nameId` (`BattleTableEntry.nameId`, `battle.h:62`).
- atacante = lado `side`, defensor = el otro. `ACTIVE_FIGHTER` en `battle.h:493`.

## 2. Dónde va el gancho y de dónde salen los atributos

**Gancho recomendado**: un solo helper del port, llamado en dos puntos del `damage.c.patch` existente (ya tiene
hunks `#ifdef NATIVE` del crítico), **justo después del ×1,5 de familia** en `adjustDamage` y en `computeMagicDamage`:

- queda antes del crítico, del damageCut y del tope 5×: el tope del juego sigue limitando los apilamientos
  (familia ×1,5 × triángulo ×2 × elemento) y damageCut conserva su sentido (resta plana al final);
- cubre físico, mágico, doble magia, pair y contraataques (vía `adjustDamage`) en ambas direcciones con 2 líneas;
- excluir el objeto 0x89 (`id == 0x89`): es un objeto, no una técnica del partner;
- alternativa descartada: envolver los punteros de `battle.c:27` y multiplicar el resultado final. Es un único hunk,
  pero aplica el multiplicador después del tope 5×, del damageCut y del 9999, y obliga a reimplementar los topes.

**Opción ini**: `attribute_triangle = 0/1` (o 0/1/2/3 para elegir preset), default 0, siguiendo el checklist de
Full EXP Share (`main.c` read_ini, global en `mods.c` + `platform.h`/`include/native.h`, `menu.c`, launcher, README).
Con 0 el helper devuelve el valor intacto: el juego base no cambia.

**Origen de los atributos** (independientes pero compatibles):

| | A. Leer el mod de especies (`native_species`) | B. El rebalance trae su propia tabla |
|---|---|---|
| Independencia | El rebalance depende del mod de especies; sin él → todo neutro (no rompe, pero la opción no hace nada) | Total |
| Coherencia con Scan/HUD | Garantizada: lo que se ve es lo que cuenta | Puede divergir si el usuario edita uno solo |
| Duplicación | Ninguna | 240 entradas duplicadas |
| Mods de terceros | Un mod que cambie atributos cambia el daño (deseado) | Dos fuentes a sincronizar |

**Recomendación: A con capa opcional de B.** El helper consulta primero una tabla propia del rebalance
(`data/mods/rebalance/*/rebalance.json`, campo `attribute` por nameId, opcional) y, si no la hay, `native_species`;
si ninguno sabe el atributo → neutro. Así: especies solo = display; rebalance solo con su tabla = funciona; ambos = coherentes.
El rebalance JSON es también el sitio natural para los números (preset/multiplicadores) y futuras reglas.

## 3. Números y efecto medido

Datos reales: 193 entradas en la tabla de batalla (todas aparecen en los 522 huecos de encuentros de `tables.json`).
Atributos de enemigos (por nameId): **Virus 102**, Data 44, Vaccine 27, Free 12, sin dato 8 (nameIds 240-247, los del
combate final: quedan neutros). Nota: el enunciado decía 94 Virus; con `00-base` actual son 102.
Partners (nameIds 1-56): Vaccine 18, Virus 15, Data 14, Free 6, Variable 2, sin dato 1.

Pares partner×enemigo (56×193 = 10.808): **51 % cambian** (26,6 % ventaja ofensiva del partner, 24,3 % desventaja), 49 % neutros.

Multiplicador medio ponderado por huecos de encuentro (522), daño hecho / daño recibido:

| Preset | Vaccine | Data | Virus | Free/Variable |
|---|---|---|---|---|
| CS ×2 / ×0,5 | ×1,44 / ×0,96 | **×0,86 / ×1,49** | ×1,17 / ×1,02 | ×1 / ×1 |
| TS ×2 / ×1 | ×1,56 / ×1,24 | ×1,14 / ×1,56 | ×1,24 / ×1,14 | ×1 / ×1 |
| Suave ×1,5 / ×0,75 | ×1,22 / ×0,98 | ×0,93 / ×1,24 | ×1,08 / ×1,01 | ×1 / ×1 |
| Muy suave ×1,25 / ×0,8 | ×1,09 / ×0,95 | ×0,92 / ×1,11 | ×1,03 / ×0,99 | ×1 / ×1 |

Lectura: como más de la mitad de los enemigos son Virus, el triángulo **no es simétrico en DW3**: los partners Vaccine
salen muy favorecidos y los Data castigados por partida doble (pegan ×0,5 a los Virus y reciben ×2 de ellos). Con CS,
un Data recibe +49 % de daño medio: en DW3 (sin 3 partners en campo a la vez rotando gratis) es demasiado.
TS (sin desventaja) sube todo el daño, incluido el recibido: acelera los combates más que equilibrarlos.
Las cifras son medias de multiplicador, no simulaciones: el tope 5× y los críticos las recortan algo en los extremos.

**Propuesta**: preset por defecto ×1,5 / ×0,75 (`suave`), con CS y TS elegibles en el JSON del rebalance para quien
quiera el modo clásico. En enteros: `result = result * mult / 64` (96/64 y 48/64), igual que `damageBonus`.

## 4. Relación con las flechas ▲▼ del menú de técnicas

Las flechas que se están haciendo deben reproducir la fórmula real; el triángulo entra en ellas **solo si la opción está
activa**. Debe existir una única función compartida, p. ej. en `platform/ui_digimon.c` (o un `platform/rebalance.c` nuevo):

```c
/* attacker vs defender by nameId: the damage multiplier in 64ths (64 = neutral; 64 also when the option is off) */
int native_attribute_mult(int attacker_name_id, int defender_name_id);
```

El patch de `damage.c` y el cálculo de las flechas la llaman ambos; así nunca divergen. Si las flechas comparan contra
un "daño base", la función devuelve 64 con la opción apagada y no hay que tocar las flechas después.
El indicador de ventaja del HUD (`native_ui_matchup`, hoy por elementos) podría mostrar también el triángulo, pero es aparte.

## 5. Saves, dificultad, riesgos, esfuerzo

- **Saves**: nada que guardar. El atributo se lee por nameId en cada golpe; la opción vive en `native.ini`. Formato de
  memory card intacto, compatible con el original. Las formas extra (DW3X) ya rompen compatibilidad por su cuenta; el
  triángulo no añade nada a eso.
- **Dificultad**: 102/193 enemigos Virus → los partners Data (14 de 56, incluidos Kotemon, Monmon, Renamon) sufren en
  la mayoría de zonas. Los jefes con `BATTLE_KIND_ESCAPE/UNK2` siguen protegidos por `WFIGHTMN_limitDamage`; el combate
  final queda neutro (nameIds sin atributo). Riesgo de jefes Virus que pegan ×2 a un Data: recomendable preset suave.
- **Riesgos técnicos**: (1) el helper corre en el camino caliente del combate: `native_species` es O(1) tras la primera
  carga, ok; (2) un `side` mal leído invertiría el triángulo para los ataques enemigos: test unitario del helper con
  pares conocidos (Agumon→Devimon, etc.); (3) el contraataque enemigo pasa por `computeCounterDamage(1, …)`: el
  atacante es el enemigo, ya cubierto; (4) que el usuario espere atributo en Free/Variable: documentar que son neutros.
- **Esfuerzo**: helper + tests 0,5 día; hunks en `damage.c.patch` (regenerar con diff) 1-2 h; opción ini/menú/launcher
  (5 idiomas) 0,5 día; JSON del rebalance y `--check-mods` 0,5 día; prueba en juego del usuario. **~2 días** en total.

## 6. Boceto (no aplicado)

```diff
--- a/src/battle/battle_mode/damage.c
+++ b/src/battle/battle_mode/damage.c
@@ adjustDamage, tras el bloque de familia (damage.c:51)
     }
+#ifdef NATIVE
+    result = FIGHTSTG_nativeAttribute(side, id, result);
+#endif
     if (user->damageBonus != 0) {
@@ computeMagicDamage, tras la familia (damage.c:171)
         result += result / 2;
     }
+#ifdef NATIVE
+    result = FIGHTSTG_nativeAttribute(side, id, result);
+#endif
     if (FIGHTSTG_rollMagicCritical(side, id) != 0) {
```

```c
#ifdef NATIVE
/* the rebalance mod's attribute triangle on a hit of side's technique id; untouched when the option is off */
static s32 FIGHTSTG_nativeAttribute(u8 side, s32 id, s32 result) {
    s32 partner, enemy;

    if (!g_attribute_triangle || id == 0x89) return result; /* 0x89: the attack item, not a technique */
    partner = GET_DIGIMON(ACTIVE_FIGHTER(0)->id)->nameId;
    enemy = FIGHTSTG_battleTableFunc(ACTIVE_FIGHTER(1)->id)->nameId;
    return side == 0 ? result * native_attribute_mult(partner, enemy) / 64
                     : result * native_attribute_mult(enemy, partner) / 64;
}
#endif
```

## Recomendación

Viable y barato (~2 días), sin tocar saves. Un único helper `native_attribute_mult` compartido por el daño y las
flechas, enganchado tras el ×1,5 de familia en `adjustDamage` y `computeMagicDamage`, opción `attribute_triangle`
default 0. Atributos: tabla propia del rebalance si la trae, si no el mod de especies, si no neutro. Números: ×1,5/×0,75
por defecto (CS ×2/×0,5 castiga demasiado a los partners Data: +49 % de daño recibido con 102/193 enemigos Virus),
CS/TS como presets opcionales. Hacerlo después de cerrar las flechas, para reutilizar su función.
