#ifndef BAEL_INDEXED_COMMANDS_H
#define BAEL_INDEXED_COMMANDS_H

#include <stdint.h>

enum {
	BAEL_INDEXED_COMMANDS_V1 = 1,
	BAEL_INDEXED_COMMANDS_HEADER = 1,
	BAEL_INDEXED_COMMANDS_STRIDE = 5,
	BAEL_INDEXED_RANGES_V2 = 2,
	BAEL_INDEXED_RANGES_STRIDE = 2
};

static const int32_t* bael_validate_indexed_commands(varray* stream, int used) {
	if (!stream || stream->at->kind != HI32 || used <= BAEL_INDEXED_COMMANDS_HEADER || used > stream->size ||
		(used - BAEL_INDEXED_COMMANDS_HEADER) % BAEL_INDEXED_COMMANDS_STRIDE != 0)
		return NULL;

	const int32_t* words = hl_aptr(stream, int32_t);
	if (words[0] != BAEL_INDEXED_COMMANDS_V1)
		return NULL;

	for (int i = BAEL_INDEXED_COMMANDS_HEADER; i < used; i += BAEL_INDEXED_COMMANDS_STRIDE)
		if (words[i] < 0 || words[i + 1] < 0 || words[i + 2] < 0 || words[i + 4] < 0)
			return NULL;

	return words + BAEL_INDEXED_COMMANDS_HEADER;
}

static const int32_t* bael_validate_indexed_ranges(varray* stream, int count, int index_limit) {
	if (!stream || stream->at->kind != HI32 || stream->size < BAEL_INDEXED_COMMANDS_HEADER ||
		count < 2 || count > (stream->size - BAEL_INDEXED_COMMANDS_HEADER) / BAEL_INDEXED_RANGES_STRIDE || index_limit < 0)
		return NULL;

	const int32_t* ranges = hl_aptr(stream, int32_t);
	if (ranges[0] != BAEL_INDEXED_RANGES_V2)
		return NULL;
	ranges += BAEL_INDEXED_COMMANDS_HEADER;

	for (int i = 0; i < count; i++) {
		const int32_t* range = ranges + i * BAEL_INDEXED_RANGES_STRIDE;
		if (range[0] < 0 || range[0] > index_limit || range[1] <= 0 || range[1] > index_limit - range[0])
			return NULL;
	}

	return ranges;
}

#endif
