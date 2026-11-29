#include <vector>

#include "check.hpp"
#include "radar_scene.hpp"
#include "widgets/radar/radar_labels.h"

// Places are in points, as the design counts: from the middle of the radar, or
// from a corner of it where an edge decides. A label lies 20 points beside its
// symbol and 14 at a corner of it, a symbol reaches 16 points, a ring keeps 6
// points to either side.

namespace {
using scene::px;

constexpr radar_box_t ring_label(int32_t radius_px) {
	const int32_t width = px(40), height = px(16);
	const int32_t x1 = scene::kCenterX - width / 2;
	const int32_t y1 = scene::kCenterY + radius_px - height / 2;
	return {x1, y1, x1 + width - 1, y1 + height - 1};
}

constexpr radar_field_t FIELD = {
	.center = {scene::kCenterX, scene::kCenterY},
	.inner = scene::kInnerPx,
	.outer = scene::kOuterPx,
	.prefer_left_after_x_px = RADAR_LABEL_FLIP_X_PX,
	.bounds = {0, 0, scene::kWidthPx - 1, scene::kHeightPx - 1},
	.ring_labels = {ring_label(scene::kInnerPx), ring_label(scene::kOuterPx)}};
constexpr radar_spot_t SIZE = {px(40), px(20)};
constexpr radar_spot_t WIDE = {px(76), px(20)};

constexpr radar_spot_t from_center(int32_t right, int32_t down) {
	return {scene::kCenterX + px(right), scene::kCenterY + px(down)};
}

// Below zero counts from the right or the bottom edge.
constexpr radar_spot_t from_corner(int32_t x, int32_t y) {
	return {x < 0 ? scene::kWidthPx + px(x) : px(x),
			y < 0 ? scene::kHeightPx + px(y) : px(y)};
}

enum Side {
	right,
	left,
	below,
	above,
	below_right,
	above_right,
	below_left,
	above_left
};

std::vector<radar_box_t> placed(const std::vector<radar_spot_t>& symbols,
								radar_spot_t size = SIZE) {
	std::vector<radar_spot_t> sizes(symbols.size(), size);
	std::vector<radar_box_t> labels(symbols.size());
	radar_labels(&FIELD, symbols.data(), sizes.data(),
				 static_cast<uint32_t>(symbols.size()), labels.data());
	return labels;
}

Side side(radar_spot_t symbol, const radar_box_t& label) {
	const bool to_right = label.x1 > symbol.x;
	const bool to_left = label.x2 < symbol.x;
	if (label.y1 > symbol.y) {
		return to_right ? below_right : to_left ? below_left : below;
	}
	if (label.y2 < symbol.y) {
		return to_right ? above_right : to_left ? above_left : above;
	}
	return to_right ? right : left;
}

bool overlap(const radar_box_t& a, const radar_box_t& b) {
	return a.x1 <= b.x2 && b.x1 <= a.x2 && a.y1 <= b.y2 && b.y1 <= a.y2;
}

radar_box_t around(radar_spot_t spot, int32_t reach) {
	return {spot.x - reach, spot.y - reach, spot.x + reach, spot.y + reach};
}

Side side_of(radar_spot_t symbol, radar_spot_t size = SIZE) {
	return side(symbol, placed({symbol}, size)[0]);
}

Side side_with_dots(radar_spot_t symbol,
					const std::vector<radar_spot_t>& dots) {
	radar_field_t field = FIELD;
	field.dots = dots.data();
	field.dot_count = static_cast<uint32_t>(dots.size());
	radar_box_t label;
	radar_labels(&field, &symbol, &SIZE, 1, &label);
	return side(symbol, label);
}

void free_space() {
	const radar_spot_t symbol = from_center(-50, -50);
	const radar_box_t label = placed({symbol})[0];
	CHECK_EQUAL(symbol.x + px(20), label.x1);
	CHECK_EQUAL(label.x1 + px(40) - 1, label.x2);
	CHECK_EQUAL(symbol.y - px(10), label.y1);
	CHECK_EQUAL(symbol.y + px(10) - 1, label.y2);
	// Further right than 100 points from the middle the left comes first.
	const int flip_x = scene::kCenterX + px(100);
	CHECK(side_of({flip_x + 1, px(10)}) == left);
	CHECK(side_of({flip_x, px(10)}) == right);
}

void rings() {
	const radar_spot_t inner_top = from_center(0, -88);
	CHECK(side_of(inner_top) == below);
	const radar_spot_t inner_left = from_center(-88, 0);
	CHECK(side_of(inner_left) == right);
	const radar_spot_t inner_northeast = from_center(62, -62);
	CHECK(side_of(inner_northeast) == right);
	const radar_spot_t outer_top = from_center(0, -176);
	CHECK(side_of(outer_top) == below);
	// Between the rings a wide label crosses one on every side: the first
	// that was tried stays, which is the left this far right. A narrow one
	// fits between them below its symbol.
	const radar_spot_t between = from_center(124, 0);
	CHECK(side_of(between, WIDE) == left);
	CHECK(side_of(between) == below);
}

void neighbours() {
	const radar_spot_t left_symbol = from_center(-60, -148);
	const radar_spot_t right_symbol = from_center(-30, -148);
	std::vector<radar_spot_t> symbols = {left_symbol, right_symbol};
	std::vector<radar_box_t> labels = placed(symbols);
	CHECK(side(symbols[0], labels[0]) != right);
	CHECK(side(symbols[1], labels[1]) == right);

	// Two above each other: on its right the label of the second would lie
	// on the label of the first and on nothing else.
	symbols = {from_center(-50, -50), from_center(-50, -34)};
	labels = placed(symbols);
	CHECK(side(symbols[0], labels[0]) == right);
	CHECK(side(symbols[1], labels[1]) == below);

	CHECK(side_of(from_center(-30, 0)) != right);
}

void dots() {
	const radar_spot_t symbol = from_corner(60, 20);
	const std::vector<radar_spot_t> ahead = {{symbol.x + px(30), symbol.y},
											 {symbol.x + px(50), symbol.y}};
	CHECK(side_with_dots(symbol, ahead) == left);
	CHECK(side_of(symbol) == right);
}

// The middle of a dot is no nearer to a label than what the label keeps off
// and the dot reaches.
void keeps_off_a_dot() {
	const radar_spot_t symbol = from_corner(60, 20);
	const int32_t label_end = symbol.x + px(20) + px(40) - 1;
	const int32_t too_near = RADAR_LABEL_CLEARANCE_PX + RADAR_DOT_RADIUS_PX;
	CHECK(side_with_dots(symbol, {{label_end + too_near, symbol.y}}) != right);
	CHECK(side_with_dots(symbol, {{label_end + too_near + 1, symbol.y}}) ==
		  right);
}

void ring_labels() {
	// Left of the label of each ring and clear of the ring itself: on the
	// right only the ring label is in the way.
	CHECK(side_of(from_center(-50, 106)) == left);
	CHECK(side_of(from_center(-50, 158)) == above);
}

void edge() {
	const radar_spot_t top_edge = from_corner(30, 6);
	CHECK(side_of(top_edge) == below);
	const radar_spot_t bottom_right_corner = from_corner(-10, -6);
	const radar_box_t label = placed({bottom_right_corner})[0];
	CHECK(side(bottom_right_corner, label) == above_left);
	CHECK_EQUAL(bottom_right_corner.x - px(14) - px(40), label.x1);
	CHECK_EQUAL(bottom_right_corner.y - px(14) - px(20), label.y1);
}

void covers_nothing() {
	const radar_spot_t with_dots = from_corner(60, 100);
	const std::vector<radar_spot_t> symbols = {from_center(-50, -50),
											   from_center(-50, -34),
											   from_center(-30, 0),
											   from_center(-50, 106),
											   from_corner(30, 6),
											   from_corner(-10, -6),
											   with_dots};
	const std::vector<radar_spot_t> dots = {
		{with_dots.x + px(30), with_dots.y},
		{with_dots.x + px(50), with_dots.y}};
	radar_field_t field = FIELD;
	field.dots = dots.data();
	field.dot_count = static_cast<uint32_t>(dots.size());
	std::vector<radar_spot_t> sizes(symbols.size(), SIZE);
	std::vector<radar_box_t> labels(symbols.size());
	radar_labels(&field, symbols.data(), sizes.data(),
				 static_cast<uint32_t>(symbols.size()), labels.data());
	for (size_t i = 0; i < labels.size(); i++) {
		const radar_box_t& label = labels[i];
		CHECK(label.x1 >= FIELD.bounds.x1 && label.y1 >= FIELD.bounds.y1 &&
			  label.x2 <= FIELD.bounds.x2 && label.y2 <= FIELD.bounds.y2);
		CHECK(!overlap(label, around(FIELD.center, px(16))));
		for (size_t other = 0; other < labels.size(); other++) {
			if (other != i) {
				CHECK(!overlap(label, labels[other]));
				CHECK(!overlap(label, around(symbols[other], px(16))));
			}
		}
		for (const radar_spot_t& dot : dots) {
			CHECK(!overlap(label, around(dot, RADAR_DOT_RADIUS_PX)));
		}
		for (const radar_box_t& ring_label : FIELD.ring_labels) {
			CHECK(!overlap(label, ring_label));
		}
	}
}
}

int main() {
	return check::run({
		TEST(free_space),
		TEST(rings),
		TEST(neighbours),
		TEST(dots),
		TEST(keeps_off_a_dot),
		TEST(ring_labels),
		TEST(edge),
		TEST(covers_nothing),
	});
}
