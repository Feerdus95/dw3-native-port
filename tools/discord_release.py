"""Posts a GitHub release's notes to the changelogs' Discord channel, in as many messages as they need.
Run by .github/workflows/discord.yml when a release is published; the channel's webhook is the repository's
secret DISCORD_WEBHOOK.

    python tools/discord_release.py EVENT.json [--dry-run]    GitHub's release event ($GITHUB_EVENT_PATH)
    python tools/discord_release.py --selftest
"""
import json
import os
import re
import sys
import time
import urllib.error
import urllib.request
from pathlib import Path

LIMIT = 1950  # Discord's is 2000 characters


def messages(tag, date, url, body):
    lines, new = [], True
    for raw in body.splitlines():
        if not raw.strip():
            new = True
        elif new or re.match(r"\s*([-*]|\d+\.) |#", raw):
            lines.append(raw.rstrip())
            new = False
        else:  # a line wrapped in the source: Discord would break it there
            lines[-1] += " " + raw.strip()
    out, cur = [], f"## {tag} · {date}\n<{url}>"
    for line in lines:
        while line:
            cut = len(line) if len(line) <= LIMIT - 100 else line.rfind(" ", 0, LIMIT - 100)
            if cut <= 0:
                cut = LIMIT - 100
            part, line = line[:cut], line[cut:].strip()
            if len(cur) + 1 + len(part) > LIMIT:
                out.append(cur)
                cur = f"-# {tag}, continued"
            cur += "\n" + part
    return out + [cur]


def post(webhook, text):
    # flags: no link previews (4)
    data = json.dumps({"content": text, "flags": 4, "allowed_mentions": {"parse": []}}).encode()
    req = urllib.request.Request(webhook + "?wait=true", data, {"Content-Type": "application/json", "User-Agent": "changelog-poster/1.0"})
    while True:
        try:
            urllib.request.urlopen(req, timeout=30).close()
            return
        except urllib.error.HTTPError as e:
            if e.code != 429:
                sys.exit(f"Discord: {e.code} {e.read().decode(errors='replace')}")
            time.sleep(float(json.load(e).get("retry_after", 5)) + 0.5)


def selftest():
    m = messages("v1", "2026-01-01", "https://x", "- one\r\n  wrapped\r\n- two\r\n\r\nend")
    assert m == ["## v1 · 2026-01-01\n<https://x>\n- one wrapped\n- two\nend"], m
    body = "\n".join(f"- {i} " + "word " * 150 for i in range(9)) + "\n- " + "long " * 900 + "\n- " + "x" * 5000
    m = messages("v1", "2026-01-01", "https://x", body)
    assert len(m) > 1 and max(map(len, m)) <= 2000, [len(t) for t in m]
    text = "".join(t.split("\n", 2 if i == 0 else 1)[-1] for i, t in enumerate(m))
    assert re.sub(r"\s", "", text) == re.sub(r"\s", "", body)
    print("selftest OK")


if __name__ == "__main__":
    sys.stdout.reconfigure(encoding="utf-8")
    if "--selftest" in sys.argv:
        selftest()
        sys.exit()
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    r = json.loads(Path(sys.argv[1]).read_text(encoding="utf-8"))["release"]
    texts = messages(r["tag_name"], r["published_at"][:10], r["html_url"], r["body"] or "")
    if "--dry-run" in sys.argv:
        print("\n\n-----\n\n".join(texts))
        sys.exit()
    webhook = os.environ.get("DISCORD_WEBHOOK")
    if not webhook:
        sys.exit("the repository has no secret DISCORD_WEBHOOK")
    for text in texts:
        post(webhook, text)
        time.sleep(1)
    print(f"{r['tag_name']}: {len(texts)} messages")
