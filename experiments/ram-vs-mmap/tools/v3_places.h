/* Names in three languages and coordinates of the v3 data sets, for the mmap
 * index builder (tools/build_index.c). The rules are the ones of the msgpack
 * builder (tools/build_msgpack.c, which keeps its own copy so that its code
 * stays unchanged) and of client/check_localized.py:
 *   - "it", the first language: the directory name;
 *   - "de", "fr": fixed vowel permutations of the directory name;
 *   - lat, lon: from a 64-bit FNV-1a hash of the place's path, in 1/10000
 *     degree, written with exactly 4 decimals. */
#ifndef POSITIONS_V3_PLACES_H
#define POSITIONS_V3_PLACES_H
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define V3_NLANGS 3
static const char *const V3_LANGS[V3_NLANGS] = { "it", "de", "fr" };

typedef struct { char plain[6], mapped[6]; unsigned char acc[6], accmap[6]; } v3_langmap;
static const v3_langmap V3_DE = { "aeiou", "uieao", {0xA0,0xA8,0xAC,0xB2,0xB9}, {0xB9,0xAC,0xA8,0xA0,0xB2} };
static const v3_langmap V3_FR = { "aeiou", "eaoui", {0xA0,0xA8,0xAC,0xB2,0xB9}, {0xA8,0xA0,0xB2,0xB9,0xAC} };

/* dst must hold strlen(src) + 1 bytes: the mapping keeps the length. */
static void v3_localize(char *dst, const char *src, int lang) {
	if (lang == 0) {
		strcpy(dst, src);
		return;
	}
	const v3_langmap *m = lang == 1 ? &V3_DE : &V3_FR;
	const unsigned char *p = (const unsigned char *)src;
	unsigned char *q = (unsigned char *)dst;
	while (*p) {
		if (*p == 0xC3 && p[1]) {
			q[0] = 0xC3;
			q[1] = p[1];
			for (int i = 0; i < 5; i++) if (m->acc[i] == p[1]) { q[1] = m->accmap[i]; break; }
			p += 2; q += 2;
		}
		else {
			*q = *p;
			const char *hit = strchr(m->plain, (char)*p);
			if (hit) *q = (unsigned char)m->mapped[hit - m->plain];
			p++; q++;
		}
	}
	*q = 0;
}

static uint64_t v3_fnv1a64(const char *salt, const char *s) {
	uint64_t h = 14695981039346656037ULL;
	for (const unsigned char *p = (const unsigned char *)salt; *p; p++) { h ^= *p; h *= 1099511628211ULL; }
	for (const unsigned char *p = (const unsigned char *)s; *p; p++) { h ^= *p; h *= 1099511628211ULL; }
	return h;
}

static int64_t v3_lat_e4(const char *rel) { return (int64_t)(v3_fnv1a64("lat:", rel) % 1800001) - 900000; }
static int64_t v3_lon_e4(const char *rel) { return (int64_t)(v3_fnv1a64("lon:", rel) % 3600001) - 1800000; }

/* Degrees with exactly 4 decimals, e.g. -35.4254. */
static void v3_coord_text(char *buf, size_t size, int64_t e4) {
	int64_t v = e4 < 0 ? -e4 : e4;
	snprintf(buf, size, "%s%lld.%04lld", e4 < 0 ? "-" : "", (long long)(v / 10000), (long long)(v % 10000));
}

#endif
