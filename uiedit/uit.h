/* .uit pictures (the format: platform/ui_doc_tex.c) to and from RGBA, straight alpha */
#ifndef DW3_UIT_H
#define DW3_UIT_H
#include <array>
#include <string>
#include <vector>
std::string uit_encode(const unsigned char *px, int w, int h);
bool uit_decode(const std::string &file, int w, int h, std::vector<unsigned char> &px); /* false: not one of that size */
#endif
