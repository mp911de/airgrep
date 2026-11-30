#!/usr/bin/env python3
"""Draws every symbol for every display at its exact pixel box. macOS only: vector work is done by raster.swift.

A symbol of straight edges is constructed on the pixel grid. Any other is drawn from its vector at eight times the
box, then placed and scaled by at most 2 % so that as little as possible of its outline is half covered, and reduced
by area. A bitmap is as large as its box, so sketch and firmware draw the same pixels at the same place.
A piece of the logo is drawn on the canvas of the logo and cut to its ink, so the pieces keep their places to each other.
A traffic symbol of the radar is a mask around its middle, and the slash of the absent battery is a bar through the
middle of its box: neither is fitted, because the display places them by their middle.
Writes ui/images/<display>/<name>.png, alpha only, ui/images/manifest.json, and ui/widgets/logo/logo_places.h, where the
logo widget reads the places of its pieces. The firmware builds its images from these files and
docs/ui-design/sketch/build_sym.py packs them for the sketch: run that after this.
"""
import json
import math
import os
import re
import subprocess
import tempfile

from PIL import Image, ImageChops, ImageDraw, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.normpath(f'{HERE}/../../components/display/ui/images')
VARIANTS = os.path.normpath(f'{HERE}/../../components/display/variants')
# The stage of a display is 480 points high.
STAGE_POINTS = 480
SUBPIXELS_PER_PIXEL = 8
MARGIN_PX = 6
SCALES = (0.98, 0.99, 1.0, 1.01, 1.02)
DISPLAYS, TARGETS = {}, {}
for display in sorted(os.listdir(VARIANTS)):
	if os.path.exists(f'{VARIANTS}/{display}/sources.cmake'):
		TARGETS[display] = re.search(r'set\(ui_target (\w+)\)', open(f'{VARIANTS}/{display}/sources.cmake').read()).group(1)
		DISPLAYS[display] = int(re.search(r'HEIGHT = (\d+);', open(f'{VARIANTS}/{display}/variant.hpp').read()).group(1)) / STAGE_POINTS

SF, SVG = 'sf', 'svg'
# name: kind, source, box in points, where it is drawn. A twin is drawn at the scale and place of its plain symbol.
VECTOR = {
	'gps_3d': (SF, 'view.3d', (34, 26), 'header'),
	'gps_2d': (SF, 'view.2d', (34, 26), 'header'),
	'gps_search': (SF, 'location.magnifyingglass', (34, 26), 'header'),
	'gps_antenna': (SF, 'antenna.radiowaves.left.and.right.slash.circle', (34, 26), 'header'),
	'gps_fault': (SF, 'location.slash:hierarchical', (34, 26), 'header'),
	'speaker': (SF, 'speaker.fill', (24, 26), 'header'),
	'wifi': (SF, 'wifi', (30, 24), 'header'),
	'bolt': (SF, 'bolt.fill', (19, 26), 'header battery'),
	'bolt_line': (SF, 'bolt.fill', (23, 32), 'charger line'),
	'track': (SVG, f'{HERE}/track.svg', (36, 34), 'radar button'),
	'track_on': (SVG, f'{HERE}/track_on.svg', (36, 34), 'radar button'),
	'bell': (SF, 'bell.fill', (24, 24), 'swipe action'),
	'chevron_left': (SF, 'chevron.left', (18, 26), 'navigation bar'),
	'chevron_right': (SF, 'chevron.right', (12, 20), 'list row'),
	'chosen': (SF, 'checkmark', (24, 22), 'selection list'),
	'check': (SF, 'checkmark', (28, 26), 'Save key'),
	'delete': (SF, 'delete.left', (34, 28), 'delete key'),
	'qrcode': (SF, 'qrcode', (150, 140), 'Wi-Fi off'),
}
TWINS = {'speaker_off': ('speaker', 'speaker.slash.fill'), 'wifi_off': ('wifi', 'wifi.slash'), 'bell_slash': ('bell', 'bell.slash.fill')}
# The bolt on the battery lies on background: the cut is the bolt grown by this many points of its 96 point drawing.
CUT = {'bolt_cut': ('bolt', 10.0, (23, 30))}
# A box that is not whole at 1.5 is chosen, not rounded.
BOXES = {'rpi-1280x720-touch': {'bolt': (29, 39), 'bolt_cut': (35, 45), 'bolt_line': (35, 48), 'battery_slash': (52, 46)}}

# Signal bars: width of a bar, gap, heights, corner radius, outline. The vector has bars of 8.51 and gaps of 2.02 px at 1,
# 12.77 and 3.03 at 1.5.
BARS = {'800x480-touch': ((30, 24), 8, 3, (15, 18, 22), 2, 2), 'rpi-1280x720-touch': ((45, 36), 13, 3, (23, 28, 33), 3, 3)}
# The logo is 480 points wide. Its pieces are drawings on the canvas of assets/logo.svg, 305 by 80 units.
LOGO = {'logo_air': 'logo_air.svg', 'logo_grep': 'logo_grep.svg', 'logo_plane': 'logo_plane.svg'}
LOGO_WIDTH, LOGO_CANVAS = 480, (305, 80)
# What the logo widget draws itself, in units of the canvas: the rectangle of the pill, the middle of the first dot,
# from dot to dot, across a dot.
LOGO_PILL, LOGO_DOT, LOGO_DOT_PITCH, LOGO_DOT_SIZE = (137.35, 2, 302.98, 78), (4.77, 13.05), 13.4, 5.5
# Plus and minus: box, length, thickness. Length and thickness share their parity, so the cross is symmetric.
CROSS = {
	'800x480-touch': ((20, 20), 14, 2),
	'rpi-1280x720-touch': ((30, 30), 21, 3),
}
# The radar turns a traffic symbol and draws it at a share of its mask, RADAR_SYMBOL_SCALE and RADAR_OWN_SYMBOL_SCALE of
# 256 in widgets/radar/radar_outline.h. A mask is 64 points wide on every display, so that share is one size in points.
# Its vector is 100 units wide.
MASK_POINTS, MASK_UNITS = 64, 100
KINDS = ('light', 'airliner', 'glider', 'helicopter', 'balloon', 'unknown', 'simple', 'paper_plane')
# The absent battery is struck through. The slash is a bar turned from upright, its cut is the bar grown at every side:
# box, thickness and length of the bar, growth, in points. The box is even in pixels, so its middle is a corner of four pixels.
SLASH_DEG = -50
SLASH_POINTS = ((34, 30), 2, 34, 2)


def box_of(name, display, points):
	scale = DISPLAYS[display]
	chosen = BOXES.get(display, {}).get(name)
	if chosen:
		return chosen
	w, h = points[0] * scale, points[1] * scale
	assert w == int(w) and h == int(h), f'{name} on {display}: {w} x {h} is not whole, choose its box'
	return int(w), int(h)


def raster(work, jobs):
	run = subprocess.run([f'{work}/raster'], input='\n'.join(jobs) + '\n', capture_output=True, text=True, check=True)
	assert 'MISSING' not in run.stdout, run.stdout
	return run.stdout.split('\n')


def sizes(work, sources):
	lines = raster(work, [f'size {kind} {source}' for kind, source in sources])
	return {(kind, source): tuple(map(float, line.split()[-2:])) for (kind, source), line in zip(sources, lines)}


def partial_coverage(alpha):
	return sum(count * a * (255 - a) for a, count in enumerate(alpha.histogram()))


def half_covered_share(alpha):
	framed = Image.new('L', (alpha.width + 2, alpha.height + 2))
	framed.paste(alpha, (1, 1))
	touching = framed.filter(ImageFilter.MinFilter(3))
	outline = sum(1 for a, least in zip(framed.tobytes(), touching.tobytes()) if a and least < 255)
	return round(sum(alpha.histogram()[64:192]) / outline, 3) if outline else 0.0


def ink(alpha):
	return sum(a * count for a, count in enumerate(alpha.histogram()))


def clipped(whole, alpha):
	return whole - ink(alpha) > max(4, whole / 2000)


def big_path(work, name, display, factor):
	return f'{work}/{display}-{name}-{factor}.png'


def placement(natural, box, factor):
	per_point = min(box[0] / natural[0], box[1] / natural[1]) * factor
	x = MARGIN_PX + (box[0] - natural[0] * per_point) / 2
	y = MARGIN_PX + (box[1] - natural[1] * per_point) / 2
	return per_point, x, y


def reduce(big, box, dx, dy, pad=(0, 0)):
	left, top = (MARGIN_PX - pad[0]) * SUBPIXELS_PER_PIXEL - dx, (MARGIN_PX - pad[1]) * SUBPIXELS_PER_PIXEL - dy
	return big.crop((left, top, left + (box[0] + 2 * pad[0]) * SUBPIXELS_PER_PIXEL, top + (box[1] + 2 * pad[1]) * SUBPIXELS_PER_PIXEL)).reduce(SUBPIXELS_PER_PIXEL)


def fit(work, name, display, box):
	best = None
	for factor in SCALES:
		big = Image.open(big_path(work, name, display, factor)).getchannel('A')
		whole = ink(big) / SUBPIXELS_PER_PIXEL / SUBPIXELS_PER_PIXEL
		for dy in range(-SUBPIXELS_PER_PIXEL // 2, SUBPIXELS_PER_PIXEL // 2 + 1):
			for dx in range(-SUBPIXELS_PER_PIXEL // 2, SUBPIXELS_PER_PIXEL // 2 + 1):
				alpha = reduce(big, box, dx, dy)
				if clipped(whole, alpha):
					continue
				score = (partial_coverage(alpha) / factor, abs(factor - 1), abs(dx) + abs(dy))
				if best is None or score < best[0]:
					best = score, factor, dx, dy, alpha
	assert best, f'{name} does not fit its box on {display}'
	return best[1:]


def save(alpha, display, name):
	picture = Image.new('RGBA', alpha.size, (0, 0, 0, 0))
	picture.putalpha(alpha)
	picture.save(f'{OUT}/{display}/{name}.png')


def rounded(draw, x0, y0, x1, y1, radius, fill):
	draw.rounded_rectangle((x0 * SUBPIXELS_PER_PIXEL, y0 * SUBPIXELS_PER_PIXEL, x1 * SUBPIXELS_PER_PIXEL - 1, y1 * SUBPIXELS_PER_PIXEL - 1), radius * SUBPIXELS_PER_PIXEL, fill=fill)


def bars(display, level):
	(w, h), width, gap, heights, radius, line = BARS[display]
	big = Image.new('L', (w * SUBPIXELS_PER_PIXEL, h * SUBPIXELS_PER_PIXEL))
	draw = ImageDraw.Draw(big)
	left, bottom = (w - 3 * width - 2 * gap) // 2, h - (h - heights[-1]) // 2
	for bar, height in enumerate(heights):
		x = left + bar * (width + gap)
		rounded(draw, x, bottom - height, x + width, bottom, radius, 255)
		if bar >= level:
			rounded(draw, x + line, bottom - height + line, x + width - line, bottom - line, max(radius - line, 0), 0)
	return big.reduce(SUBPIXELS_PER_PIXEL)


def cross(display, plus):
	(w, h), length, thick = CROSS[display]
	big = Image.new('L', (w * SUBPIXELS_PER_PIXEL, h * SUBPIXELS_PER_PIXEL))
	draw = ImageDraw.Draw(big)
	x, y = (w - length) // 2, (h - thick) // 2
	rounded(draw, x, y, x + length, y + thick, thick / 2, 255)
	if plus:
		x, y = (w - thick) // 2, (h - length) // 2
		rounded(draw, x, y, x + thick, y + length, thick / 2, 255)
	return big.reduce(SUBPIXELS_PER_PIXEL)


def magnifyingglass(work, display, source):
	w, h = box_of(source, display, (36, 34))
	width, height = sizes(work, [('sf-zoom', source)])['sf-zoom', source]
	path = f'{work}/{source}.png'
	raster(work, [f'draw sf-zoom {source} {math.ceil(width)} {math.ceil(height)} 1 0 0 {path}'])
	left, top, right, bottom = Image.open(path).getchannel('A').getbbox()
	scale = h / (bottom - top)
	x = (w - (right - left) * scale) / 2 + 1 - left * scale
	raster(work, [f'draw sf-zoom {source} {w} {h} {scale} {x} {-top * scale} {path}'])
	return Image.open(path).getchannel('A').point(lambda coverage: round(255 * (coverage / 255) ** 0.88))


def bar(work, display, name, box, thick, length):
	"""A bar through the middle of its box, drawn from a vector as every symbol that is not on the pixel grid."""
	source, path = f'{work}/{display}-{name}.svg', f'{work}/{display}-{name}.png'
	open(source, 'w').write(f'<svg xmlns="http://www.w3.org/2000/svg" width="{box[0]}" height="{box[1]}">'
		f'<rect x="{(box[0] - thick) / 2}" y="{(box[1] - length) / 2}" width="{thick}" height="{length}" '
		f'transform="rotate({SLASH_DEG} {box[0] / 2} {box[1] / 2})"/></svg>')
	raster(work, [f'draw svg {source} {box[0] * SUBPIXELS_PER_PIXEL} {box[1] * SUBPIXELS_PER_PIXEL} {SUBPIXELS_PER_PIXEL} 0 0 {path}'])
	big = Image.open(path).getchannel('A')
	alpha = big.reduce(SUBPIXELS_PER_PIXEL)
	assert not clipped(ink(big) / SUBPIXELS_PER_PIXEL / SUBPIXELS_PER_PIXEL, alpha), name
	return alpha


def nearest(value):
	"""The nearest whole number, a half goes up: the rule of the sketch."""
	return math.floor(value + 0.5)


def logo_places(display, entries):
	"""The block of logo_places.h for a display: the pieces where the manifest has them, pill and dots from the vector."""
	per_unit = LOGO_WIDTH * DISPLAYS[display] / LOGO_CANVAS[0]
	left, top, right, bottom = (nearest(edge * per_unit) for edge in LOGO_PILL)
	places = {'PILL_X': left, 'PILL_Y': top, 'PILL_WIDTH': right - left, 'PILL_HEIGHT': bottom - top}
	for piece in ('air', 'grep', 'plane'):
		places[f'{piece.upper()}_X'], places[f'{piece.upper()}_Y'] = entries[f'logo_{piece}']['at']
	places.update({'DOT_SIZE': nearest(LOGO_DOT_SIZE * per_unit), 'DOT_FIRST_X': nearest(LOGO_DOT[0] * per_unit * 10),
		'DOT_FIRST_Y': nearest(LOGO_DOT[1] * per_unit * 10), 'DOT_PITCH': nearest(LOGO_DOT_PITCH * per_unit * 10)})
	return ''.join(f'#define {name} {value}\n' for name, value in places.items())


def grown(alpha, radius):
	out = alpha.copy()
	for step in range(72):
		angle = math.radians(step * 5)
		out = ImageChops.lighter(out, ImageChops.offset(alpha, round(radius * math.cos(angle)), round(radius * math.sin(angle))))
	return out


def twin_offset(work, natural_sizes, plain, slashed):
	"""Where the plain symbol lies inside its slashed one, in points: both are drawn at one scale, they overlap most there."""
	jobs, pictures = [], []
	for source, size in ((plain, natural_sizes[SF, plain]), (slashed, natural_sizes[SF, slashed])):
		path = f'{work}/twin-{source}.png'
		jobs.append(f'draw sf {source} {round(size[0] * 2)} {round(size[1] * 2)} 2 0 0 {path}')
		pictures.append(path)
	raster(work, jobs)
	twin, own = (Image.open(path).getchannel('A') for path in pictures)
	best = None
	for dy in range(own.height - twin.height + 1):
		for dx in range(own.width - twin.width + 1):
			shared = sum(ImageChops.darker(twin, own.crop((dx, dy, dx + twin.width, dy + twin.height))).histogram()[128:])
			if best is None or shared > best[0]:
				best = shared, dx, dy
	return best[1] / 2, best[2] / 2


def main():
	with tempfile.TemporaryDirectory(prefix='airgrep-symbols-') as work:
		subprocess.run(['swiftc', '-O', f'{HERE}/raster.swift', '-o', f'{work}/raster'], check=True)
		natural_sizes = sizes(work, sorted({(kind, source) for kind, source, _, _ in VECTOR.values()} | {(SF, slashed) for _, slashed in TWINS.values()}))
		manifest = {}
		for display in DISPLAYS:
			os.makedirs(f'{OUT}/{display}', exist_ok=True)
			entries = manifest[display] = {}
			jobs = []
			for name, (kind, source, points, _) in VECTOR.items():
				box = box_of(name, display, points)
				for factor in SCALES:
					per_point, x, y = placement(natural_sizes[kind, source], box, factor)
					jobs.append(f'draw {kind} {source} {(box[0] + 2 * MARGIN_PX) * SUBPIXELS_PER_PIXEL} {(box[1] + 2 * MARGIN_PX) * SUBPIXELS_PER_PIXEL} {per_point * SUBPIXELS_PER_PIXEL} {x * SUBPIXELS_PER_PIXEL} {y * SUBPIXELS_PER_PIXEL} {big_path(work, name, display, factor)}')
			raster(work, jobs)
			fitted = {}
			for name, (kind, source, points, where) in VECTOR.items():
				box = box_of(name, display, points)
				factor, dx, dy, alpha = fitted[name] = (*fit(work, name, display, box),)
				centred = reduce(Image.open(big_path(work, name, display, 1.0)).getchannel('A'), box, 0, 0)
				save(alpha, display, name)
				entries[name] = {'box': box, 'where': where, 'source': os.path.basename(source), 'made': 'vector, fitted', 'scale': factor,
					'offset': [dx / SUBPIXELS_PER_PIXEL, dy / SUBPIXELS_PER_PIXEL], 'half_covered': half_covered_share(alpha), 'half_covered_unfitted': half_covered_share(centred), 'ink': alpha.getbbox()}
			for name, (plain, slashed) in TWINS.items():
				_, plain_source, points, where = VECTOR[plain]
				box = box_of(plain, display, points)
				factor, dx, dy, _ = fitted[plain]
				per_point, x, y = placement(natural_sizes[SF, plain_source], box, factor)
				inside = twin_offset(work, natural_sizes, plain_source, slashed)
				natural = natural_sizes[SF, slashed]
				# The slash sticks out of the box of the plain symbol. The box grows by whole pixels at every side, so its centre stays.
				left, top = x - MARGIN_PX - inside[0] * per_point, y - MARGIN_PX - inside[1] * per_point
				right, bottom = left + natural[0] * per_point - box[0], top + natural[1] * per_point - box[1]
				pad = (max(0, math.ceil(max(-left, right) + 0.5)), max(0, math.ceil(max(-top, bottom) + 0.5)))
				reach = max(MARGIN_PX, pad[0] + 1, pad[1] + 1)
				path = f'{work}/{display}-{name}.png'
				raster(work, [f'draw sf {slashed} {(box[0] + 2 * reach) * SUBPIXELS_PER_PIXEL} {(box[1] + 2 * reach) * SUBPIXELS_PER_PIXEL} {per_point * SUBPIXELS_PER_PIXEL} '
					f'{(left + reach) * SUBPIXELS_PER_PIXEL} {(top + reach) * SUBPIXELS_PER_PIXEL} {path}'])
				big = Image.open(path).getchannel('A')
				start = ((reach - pad[0]) * SUBPIXELS_PER_PIXEL - dx, (reach - pad[1]) * SUBPIXELS_PER_PIXEL - dy)
				alpha = big.crop((*start, start[0] + (box[0] + 2 * pad[0]) * SUBPIXELS_PER_PIXEL, start[1] + (box[1] + 2 * pad[1]) * SUBPIXELS_PER_PIXEL)).reduce(SUBPIXELS_PER_PIXEL)
				assert clipped(ink(big) / SUBPIXELS_PER_PIXEL / SUBPIXELS_PER_PIXEL, alpha) is False, name
				save(alpha, display, name)
				entries[name] = {'box': list(alpha.size), 'where': where, 'source': slashed, 'made': f'vector, at the scale and place of {plain}',
					'grown': pad, 'scale': factor, 'offset': [dx / SUBPIXELS_PER_PIXEL, dy / SUBPIXELS_PER_PIXEL], 'half_covered': half_covered_share(alpha), 'ink': alpha.getbbox()}
			for name, (plain, points_grown, points) in CUT.items():
				_, source, plain_points, where = VECTOR[plain]
				plain_box, box = box_of(plain, display, plain_points), box_of(name, display, points)
				assert (box[0] - plain_box[0]) % 2 == 0 and (box[1] - plain_box[1]) % 2 == 0, f'{name} must share the centre of {plain}'
				factor, dx, dy, _ = fitted[plain]
				pad = ((box[0] - plain_box[0]) // 2, (box[1] - plain_box[1]) // 2)
				per_point = placement(natural_sizes[SF, source], plain_box, factor)[0]
				assert max(pad) < MARGIN_PX
				big = grown(Image.open(big_path(work, plain, display, factor)).getchannel('A'), points_grown * per_point * SUBPIXELS_PER_PIXEL)
				alpha = reduce(big, plain_box, dx, dy, pad)
				save(alpha, display, name)
				entries[name] = {'box': box, 'where': where, 'source': source, 'made': f'{plain} grown by {round(points_grown * per_point, 2)} px',
					'half_covered': half_covered_share(alpha), 'ink': alpha.getbbox()}
			for level in range(4):
				alpha = bars(display, level)
				save(alpha, display, f'signal_{level}')
				entries[f'signal_{level}'] = {'box': list(alpha.size), 'where': 'Satellites row', 'source': 'constructed', 'made': 'constructed',
					'half_covered': half_covered_share(alpha), 'ink': alpha.getbbox()}
			for name in ('plus', 'minus'):
				stepper = f'stepper_{name}'
				alpha = cross(display, name == 'plus')
				save(alpha, display, stepper)
				entries[stepper] = {'box': list(alpha.size), 'where': 'brightness stepper', 'source': 'constructed', 'made': 'constructed',
					'half_covered': half_covered_share(alpha), 'ink': alpha.getbbox()}
			for name, source in (('zoomin', 'plus.magnifyingglass'), ('zoomout', 'minus.magnifyingglass')):
				alpha = magnifyingglass(work, display, source)
				save(alpha, display, name)
				entries[name] = {'box': list(alpha.size), 'where': 'radar button', 'source': source, 'made': 'native SF symbol, fitted to ink height',
					'half_covered': half_covered_share(alpha), 'ink': alpha.getbbox()}
			size = MASK_POINTS * DISPLAYS[display]
			assert size % 2 == 0, f'the middle of a mask of {size} pixels on {display} is no corner of four pixels'
			size = int(size)
			raster(work, [f'draw svg {OUT}/traffic/{kind}.svg {size * SUBPIXELS_PER_PIXEL} {size * SUBPIXELS_PER_PIXEL} {size / MASK_UNITS * SUBPIXELS_PER_PIXEL} 0 0 {work}/{display}-symbol_{kind}.png'
				for kind in KINDS])
			for kind in KINDS:
				big = Image.open(f'{work}/{display}-symbol_{kind}.png').getchannel('A')
				alpha = big.reduce(SUBPIXELS_PER_PIXEL)
				assert not clipped(ink(big) / SUBPIXELS_PER_PIXEL / SUBPIXELS_PER_PIXEL, alpha), kind
				save(alpha, display, f'symbol_{kind}')
				entries[f'symbol_{kind}'] = {'box': list(alpha.size), 'where': 'radar', 'source': f'traffic/{kind}.svg',
					'made': 'vector, around the middle of the mask', 'half_covered': half_covered_share(alpha), 'ink': alpha.getbbox()}
			points, thick, length, cut = SLASH_POINTS
			box = box_of('battery_slash', display, points)
			assert box[0] % 2 == 0 and box[1] % 2 == 0, f'the middle of the slash on {display} is no corner of four pixels'
			thick, length, cut = (round(value * DISPLAYS[display]) for value in (thick, length, cut))
			for name, more in (('battery_slash', 0), ('battery_slash_cut', cut)):
				alpha = bar(work, display, name, box, thick + 2 * more, length + 2 * more)
				save(alpha, display, name)
				entries[name] = {'box': list(alpha.size), 'where': 'header battery', 'source': 'constructed',
					'made': f'bar of {thick + 2 * more} by {length + 2 * more} px, turned by {SLASH_DEG} degrees',
					'half_covered': half_covered_share(alpha), 'ink': alpha.getbbox()}
			width = LOGO_WIDTH * DISPLAYS[display]
			assert width == int(width), f'the logo on {display} is {width} pixels wide, not whole'
			canvas = (int(width), math.ceil(LOGO_CANVAS[1] * width / LOGO_CANVAS[0]))
			raster(work, [f'draw svg {HERE}/{source} {canvas[0] * SUBPIXELS_PER_PIXEL} {canvas[1] * SUBPIXELS_PER_PIXEL} {width / LOGO_CANVAS[0] * SUBPIXELS_PER_PIXEL} 0 0 {work}/{display}-{name}.png'
				for name, source in LOGO.items()])
			for name, source in LOGO.items():
				whole = Image.open(f'{work}/{display}-{name}.png').getchannel('A').reduce(SUBPIXELS_PER_PIXEL)
				box = whole.getbbox()
				alpha = whole.crop(box)
				save(alpha, display, name)
				entries[name] = {'box': list(alpha.size), 'at': box[:2], 'where': 'startup logo', 'source': source,
					'made': 'vector, on the canvas of the logo', 'half_covered': half_covered_share(alpha), 'ink': alpha.getbbox()}
		logo = {'pill': LOGO_PILL, 'dot': LOGO_DOT, 'dot_pitch': LOGO_DOT_PITCH, 'dot_size': LOGO_DOT_SIZE}
		json.dump({**manifest, 'logo': logo}, open(f'{OUT}/manifest.json', 'w'), indent='\t')
		blocks = ''.join(f'#{"elif" if place else "if"} AIRGREP_UI_COMPILE_TARGET == AIRGREP_UI_TARGET_{TARGETS[display].upper()}\n'
			+ logo_places(display, manifest[display]) for place, display in enumerate(DISPLAYS))
		open(f'{OUT}/../widgets/logo/logo_places.h', 'w').write(
			'/* Written by tools/symbols/symbols.py with the bitmaps of the logo. Where its pieces lie on each display, in pixels:\n'
			' * the bitmaps as images/manifest.json has them, the pill as its rectangle in assets/logo.svg on whole pixels. The\n'
			' * middle of the first dot and the way from dot to dot are tenths of a pixel. */\n'
			'#ifndef AIRGREP_LOGO_PLACES_H\n#define AIRGREP_LOGO_PLACES_H\n\n' + blocks +
			'#else\n#error "tools/symbols/symbols.py draws no logo for this display"\n#endif\n\n#endif\n')
		print({display: len(entries) for display, entries in manifest.items()})


if __name__ == '__main__':
	main()
