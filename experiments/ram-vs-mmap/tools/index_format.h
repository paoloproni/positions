/* Layout of the precompiled index file (index.bin) shared by the builder
 * (tools/build_index.c) and the server module (variants/mmap/mod_positions_mmap.c).
 * The file is written and read on the same machine, so byte order and struct
 * layout are the native ones. The structs have no padding by construction.
 *
 * File: idx_header, then nnodes idx_node, then ncaps idx_cap, then the blob
 * (names and response bodies). Offsets are absolute file offsets.
 * Node 0 is the root. The children of a node are contiguous and sorted by
 * name (byte order), so a path component is found by binary search. The
 * bodies are complete response payloads:
 *   pos_*  -> body of /positions on this node
 *   tree_* -> body of /tree on this node
 *   cap body -> body of /italiancaps for this code
 */
#ifndef POSITIONS_INDEX_FORMAT_H
#define POSITIONS_INDEX_FORMAT_H
#include <stdint.h>

#define IDX_MAGIC "POSIDX1\0"

typedef struct {
	char magic[8];
	uint64_t nnodes;
	uint64_t nodes_off;
	uint64_t ncaps;
	uint64_t caps_off;
	uint64_t file_size;
} idx_header;

typedef struct {
	uint64_t name_off;
	uint64_t pos_off;
	uint64_t tree_off;
	uint64_t first_child;  /* index of the first child in the node array */
	uint32_t nchildren;
	uint32_t name_len;
	uint32_t pos_len;
	uint32_t tree_len;
} idx_node;

typedef struct {
	uint64_t body_off;
	uint32_t code;         /* numeric value of the 5-digit postal code */
	uint32_t body_len;
} idx_cap;

/* Version 2 ("POSIDX2"), written for data sets with names in several
 * languages and coordinates (the v3 data sets). The header carries the
 * language table; every node has one /positions body and one /tree body per
 * language, in which every name is in that language. A request picks one
 * language for the requested place and gets that body. idx_cap and the blob
 * are as in version 1. */
#define IDX_MAGIC_2 "POSIDX2\0"
#define IDX_MAX_LANGS 4

typedef struct {
	char magic[8];
	uint64_t nnodes;
	uint64_t nodes_off;
	uint64_t ncaps;
	uint64_t caps_off;
	uint64_t file_size;
	uint32_t nlangs;
	uint32_t reserved;
	char langs[IDX_MAX_LANGS][8];   /* language codes, NUL padded; langs[0] first */
} idx_header2;

typedef struct {
	uint64_t name_off;
	uint64_t first_child;
	uint64_t pos_off[IDX_MAX_LANGS];
	uint64_t tree_off[IDX_MAX_LANGS];
	uint32_t pos_len[IDX_MAX_LANGS];
	uint32_t tree_len[IDX_MAX_LANGS];
	uint32_t nchildren;
	uint32_t name_len;      /* name in the first language: the lookup key */
	uint32_t lang_mask;     /* bit i set: the place has a name in langs[i] */
	uint32_t primary;       /* index of the place's first language */
} idx_node2;

#endif
