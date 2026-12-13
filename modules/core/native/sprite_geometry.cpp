#include "jobs_bridge.h"
#include "bael_native.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

using bael::jobs::Context;

struct Sprite {
	double x, y, dx, dy, width, height, scaleX, scaleY, rotation;
	float uv[4][2];
	float color[4];
	std::byte padding[8];
};

struct Vertex {
	float x, y, u, v;
	float color[4];
};

struct Quad {
	Vertex vertices[4];
};

static_assert(sizeof(Sprite) == 128 && sizeof(Quad) == sizeof(Sprite));

void build_quads(std::byte* geometry, size_t begin, size_t end) {
	for (size_t i = begin; i < end; ++i) {
		auto* slot = geometry + i * sizeof(Sprite);
		Sprite sprite;
		std::memcpy(&sprite, slot, sizeof(Sprite));

		const double c = std::cos(sprite.rotation), s = std::sin(sprite.rotation);
		const double x[]{sprite.dx * sprite.scaleX, (sprite.dx + sprite.width) * sprite.scaleX};
		const double y[]{sprite.dy * sprite.scaleY, (sprite.dy + sprite.height) * sprite.scaleY};

		Quad result;
		for (size_t j = 0; j < 4; ++j) {
			const double px = x[j & 1], py = y[j >> 1];
			auto& vertex = result.vertices[j];
			vertex.x = static_cast<float>(px * c - py * s + sprite.x);
			vertex.y = static_cast<float>(py * c + px * s + sprite.y);
			vertex.u = sprite.uv[j][0];
			vertex.v = sprite.uv[j][1];
			std::memcpy(vertex.color, sprite.color, sizeof(vertex.color));
		}
		std::memcpy(slot, &result, sizeof(result));
	}
}

}

HL_PRIM void HL_NAME(build_sprite_geometry)(vbyte* buffer, int size, int count, int workers) {
	if (!buffer || count < 1 || size < 0 || static_cast<size_t>(count) > static_cast<size_t>(size) / sizeof(Sprite))
		hl_error("Invalid sprite geometry range");

	auto* geometry = reinterpret_cast<std::byte*>(buffer);
	if (workers > 0 && count >= 1024) {
		const bool ran = bael_run_jobs(static_cast<unsigned>(workers), count, 512, geometry,
			[](Context&, void* data, size_t begin, size_t end) {
				build_quads(static_cast<std::byte*>(data), begin, end);
			}, nullptr, buffer);
		if (ran)
			return;
	}

	build_quads(geometry, 0, static_cast<size_t>(count));
}
DEFINE_PRIM(_VOID, build_sprite_geometry, _BYTES _I32 _I32 _I32);

namespace {

template <size_t Stride>
bool pack_instances(const vbyte* source, size_t source_count, const int32_t* slots, int count, vbyte* output) {
	constexpr auto record_bytes = Stride * sizeof(float);
	for (int first = 0; first < count;) {
		const auto slot = static_cast<size_t>(slots[first]);
		if (slot >= source_count)
			return false;

		int end = first + 1;
		while (end < count && static_cast<size_t>(slots[end]) == slot + static_cast<size_t>(end - first))
			++end;

		const auto run = static_cast<size_t>(end - first);
		if (run > source_count - slot)
			return false;

		std::memcpy(output + static_cast<size_t>(first) * record_bytes, source + slot * record_bytes, run * record_bytes);
		first = end;
	}
	return true;
}

constexpr int SpriteBlockSize = 64;

bool outside(double left, double right, double top, double bottom, double x_min, double x_max, double y_min, double y_max) {
	return right < x_min || left > x_max || bottom < y_min || top > y_max;
}

}

HL_PRIM bool HL_NAME(pack_sprite_instances)(vbyte* source, int source_floats, vbyte* selection, int count,
	vbyte* output, int stride) {
	if (!source || !selection || !output || count < 0 || (stride != 12 && stride != 15) ||
		source_floats < 0 || count > source_floats / stride)
		return false;

	auto* slots = reinterpret_cast<const int32_t*>(selection);
	const auto source_count = static_cast<size_t>(source_floats / stride);
	if (stride == 12)
		return pack_instances<12>(source, source_count, slots, count, output);

	return pack_instances<15>(source, source_count, slots, count, output);
}
DEFINE_PRIM(_BOOL, pack_sprite_instances, _BYTES _I32 _BYTES _I32 _BYTES _I32);

HL_PRIM int HL_NAME(select_sprite_instances)(vbyte* order_bytes, int start, int end, vbyte* texture_bytes,
	vbyte* bounds_bytes, vbyte* selected_bytes, vbyte* block_bytes, double left, double right, double top, double bottom) {
	if (!order_bytes || !texture_bytes || !bounds_bytes || !selected_bytes || start < 0 || end < start)
		return -1;

	const auto* order = reinterpret_cast<const int32_t*>(order_bytes);
	const auto* textures = reinterpret_cast<const int32_t*>(texture_bytes);
	const auto* bounds = reinterpret_cast<const double*>(bounds_bytes);
	auto* selected = reinterpret_cast<int32_t*>(selected_bytes);
	int count = 0;

	if (block_bytes) {
		const auto* blocks = reinterpret_cast<const double*>(block_bytes);
		for (int first = start; first < end;) {
			const auto block = first / SpriteBlockSize;
			const auto* extent = blocks + static_cast<size_t>(block) * 4;
			const auto next = std::min(end, (block + 1) * SpriteBlockSize);
			if (!outside(extent[0], extent[1], extent[2], extent[3], left, right, top, bottom)) {
				const bool inside = extent[0] >= left && extent[1] <= right && extent[2] >= top && extent[3] <= bottom;
				const auto* box = bounds + static_cast<size_t>(block) * SpriteBlockSize * 4;
				for (int slot = first; slot < next; ++slot) {
					const auto i = slot % SpriteBlockSize;
					if (textures[slot] > 0 && (inside || !outside(box[i], box[i + SpriteBlockSize],
						box[i + SpriteBlockSize * 2], box[i + SpriteBlockSize * 3], left, right, top, bottom)))
						selected[count++] = slot;
				}
			}
			first = next;
		}
		return count;
	}

	for (int i = start; i < end; ++i) {
		const auto slot = order[i];
		if (slot < 0 || textures[slot] <= 0)
			continue;

		const auto index = static_cast<size_t>(slot);
		const auto b = index / SpriteBlockSize * SpriteBlockSize * 4 + index % SpriteBlockSize;
		if (!outside(bounds[b], bounds[b + SpriteBlockSize], bounds[b + SpriteBlockSize * 2],
			bounds[b + SpriteBlockSize * 3], left, right, top, bottom))
			selected[count++] = slot;
	}
	return count;
}
DEFINE_PRIM(_I32, select_sprite_instances, _BYTES _I32 _I32 _BYTES _BYTES _BYTES _BYTES _F64 _F64 _F64 _F64);
