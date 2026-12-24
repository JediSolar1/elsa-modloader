#include "elsa.hpp"
bool StrEq(const char* a, const char* b) { while (*a && *a == *b) a++, b++; return *a == *b; }
bool Starts(const char* s, const char* p) { while (*p) if (*s++ != *p++) return false; return true; }
void Copy(char* d, const char* s, size_t n) {
    size_t i = 0; for (; i + 1 < n && s[i]; i++) d[i] = s[i];
    while (s[i] && i && ((u8)s[i] & 0xc0) == 0x80) i--;          // do not cut a letter in half
    d[i] = 0;
}
Line& Line::operator<<(const char* s) { while (*s && p < e) *p++ = *s++; *p = 0; return *this; }
Line& Line::operator<<(long v) { char t[24]; int n = 0; bool neg = v < 0; u64 u = neg ? 0 - (u64)v : v; do t[n++] = '0' + u % 10; while (u /= 10); if (neg) t[n++] = '-'; while (n && p < e) *p++ = t[--n]; *p = 0; return *this; }
u64 Hash(const char* s) { u64 h = 0xcbf29ce484222325; for (; *s; s++) h = (h ^ (u8)*s) * 0x100000001b3; return h; }
void Utf16(char16_t* d, const char* s, int n) {
    int i = 0; while (*s && i + 1 < n) { u32 c = (u8)*s++; int k = c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0; if (c >= 0xf0) { d[i++] = '?'; while (((u8)*s & 0xc0) == 0x80) s++; continue; }
        if (k) { c &= k == 1 ? 0x1f : 0xf; while (k-- && *s) c = c << 6 | ((u8)*s++ & 0x3f); } d[i++] = c; }
    d[i] = 0;
}
s32 Num(const char* s) { s32 v = 0; while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0'); return v; }
// Next "key=value" line; changes the buffer. Lines without "=" and lines that start with # are skipped.
bool Ini(char*& p, char*& key, char*& val) {
    while (*p) {
        char* l = p; while (*p && *p != '\n') p++; if (*p) *p++ = 0;
        char* z = l + strlen(l); while (z > l && (u8)z[-1] <= ' ') *--z = 0;
        while (*l == ' ' || *l == '\t') l++;
        char* q = l; while (*q && *q != '=') q++;
        if (*l == '#' || !*q) continue;
        val = q + 1; while (*val == ' ') val++; while (q > l && q[-1] == ' ') q--; *q = 0; key = l; return true;
    }
    return false;
}
