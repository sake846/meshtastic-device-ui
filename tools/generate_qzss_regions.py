"""Generate the TFT warning overlay from sibling qzss-dashboard and firmware checkouts."""

import re
from collections import defaultdict
from pathlib import Path

ui = Path(__file__).resolve().parents[1]
dashboard = ui.parent / "qzss-dashboard/src"
firmware = ui.parent / "meshtastic-firmware/src/gps"
tables = (firmware / "QzssDcrCodeTables.h").read_text(encoding="utf8")
gis = (dashboard / "JmaAreas.h").read_text(encoding="utf8")
rivers = (dashboard / "FloodRiverData.h").read_text(encoding="utf8")
areas = defaultdict(list)


def numbers(text):
    return list(map(int, re.findall(r"-?\d+", text)))


def simplify(points, tolerance):
    if len(points) <= 2:
        return points
    x, y = points[0]
    dx, dy = points[-1][0] - x, points[-1][1] - y
    length = dx * dx + dy * dy or 1
    best, split = tolerance**2, None
    for i, (a, b) in enumerate(points[1:-1], 1):
        t = min(1, max(0, ((a - x) * dx + (b - y) * dy) / length))
        distance = (a - x - t * dx) ** 2 + (b - y - t * dy) ** 2
        if distance > best:
            best, split = distance, i
    if split is None:
        return [points[0], points[-1]]
    return simplify(points[: split + 1], tolerance)[:-1] + simplify(
        points[split:], tolerance
    )


def join_river(lines):
    # Only merge segments meeting at the same unbranched endpoint.
    edges = list(dict.fromkeys(min(tuple(p), tuple(reversed(p))) for p in lines))
    ends = defaultdict(list)
    for i, edge in enumerate(edges):
        ends[edge[0]].append(i)
        ends[edge[-1]].append(i)
    used = set()
    for i, edge in enumerate(edges):
        if i in used:
            continue
        used.add(i)
        line = list(edge)
        for _ in range(2):
            while len(ends[line[-1]]) == 2:
                j = next((j for j in ends[line[-1]] if j not in used), None)
                if j is None:
                    break
                used.add(j)
                segment = edges[j]
                if segment[0] != line[-1]:
                    segment = segment[::-1]
                line.extend(segment[1:])
            line.reverse()
        yield line


def extent(points):
    x, y = zip(*points)
    return max(max(x) - min(x), max(y) - min(y))


def centroid(lines):
    area, weighted_x, weighted_y = 0, 0, 0
    coordinates = []
    for line in lines:
        coordinates.extend(line)
        if len(line) < 3:
            continue
        closed = line if line[0] == line[-1] else line + [line[0]]
        for (x0, y0), (x1, y1) in zip(closed, closed[1:]):
            cross = x0 * y1 - x1 * y0
            area += cross
            weighted_x += (x0 + x1) * cross
            weighted_y += (y0 + y1) * cross
    if area:
        return round(weighted_x / (3 * area)), round(weighted_y / (3 * area))
    return tuple(
        round(sum(point[i] for point in coordinates) / len(coordinates))
        for i in range(2)
    )


def encode(line, tolerance):
    simple = simplify(line, tolerance)
    if line[0] == line[-1] and len(simple) < 4:
        simple = simplify(line, 1)
    x0 = min(x for x, y in simple)
    y0 = min(y for x, y in simple)
    step = max(1, (extent(simple) + 254) // 255)
    assert step < 128
    assert -32768 <= x0 <= 32767 and -32768 <= y0 <= 32767
    points = []
    for x, y in simple:
        dx, dy = round((x - x0) / step), round((y - y0) / step)
        assert 0 <= dx <= 255 and 0 <= dy <= 255
        packed = dx | (dy << 8)
        if not points or packed != points[-1]:
            points.append(packed)
    assert 1 <= len(points) < 512, (key, len(points))
    return (x0 & 65535, y0 & 65535, (step << 9) | len(points), *points)


paths = numbers(gis.split("paths[] = {")[1].split("};")[0])
for row in re.findall(r"\{([\d,-]+)\}", gis.split("areas[] = {")[1]):
    key, start, end, *_ = numbers(row)
    hazard, code = divmod(key, 10000000)
    if hazard not in (1, 5, 8, 10, 14):
        continue
    while start < end:
        count = paths[start]
        start += 1
        stop = start + count * 2
        areas[hazard, code].append(
            list(zip(paths[start:stop:2], paths[start + 1 : stop : 2]))
        )
        start = stop

deltas = numbers(rivers.split("deltas[] = {")[1].split("};")[0])
for row in re.findall(r"\{([\dULL,-]+)\}", rivers.split("paths[] = {")[1]):
    code, start, count, x, y = numbers(row)
    line = []
    for i in range(count):
        if i:
            x += deltas[2 * (start + i - 1)]
            y += deltas[2 * (start + i - 1) + 1]
        point = (round(x / 10) - 136000, round(y / 10) - 35000)
        if not line or line[-1] != point:
            line.append(point)
    if len(line) > 1:
        areas[11, code].append(line)

prefectures = "北海道 青森県 岩手県 宮城県 秋田県 山形県 福島県 茨城県 栃木県 群馬県 埼玉県 千葉県 東京都 神奈川県 新潟県 富山県 石川県 福井県 山梨県 長野県 岐阜県 静岡県 愛知県 三重県 滋賀県 京都府 大阪府 兵庫県 奈良県 和歌山県 鳥取県 島根県 岡山県 広島県 山口県 徳島県 香川県 愛媛県 高知県 福岡県 佐賀県 長崎県 熊本県 大分県 宮崎県 鹿児島県 沖縄県".split()
weather_prefectures = {name: i for i, name in enumerate(prefectures, 1) if 1 < i < 47}
eew_prefectures = {
    name.removesuffix(suffix): i
    for name, i in weather_prefectures.items()
    for suffix in ("県", "府", "都")
    if name.endswith(suffix)
}


def shared_prefecture(hazard, name):
    if hazard == 10:
        return weather_prefectures.get(name)
    if hazard == 1:
        return eew_prefectures.get(name)
    return None


geometry, references, index = [], [], []
paths_by_data, offsets = {}, {}
for hazard, table in [
    (1, "Eew"),
    (5, "Tsunami"),
    (10, "Weather"),
    (11, "Flood"),
    (14, "Marine"),
]:
    entries = tables.split("k" + table + "ForecastRegion[] = {")[1].split("};")[0]
    names = set()
    for code, name in re.findall(r'\{(\d+)ULL, "([^"]+)"\}', entries):
        key = (hazard, int(code) // 100 if hazard == 11 else int(code))
        if name in names or not areas[key] or name.isascii():
            continue
        names.add(name)
        prefecture = shared_prefecture(hazard, name)
        if prefecture:
            index.append((name, hazard, prefecture, 0))
            continue
        if key not in offsets:
            lines = areas[key]
            if hazard == 11:
                lines = list(join_river(lines))
            group = []
            span = max(map(extent, lines))
            for line in lines:
                size = extent(line)

                if size == 0:
                    continue
                tolerance = span / 60 if hazard == 11 else min(45, size / 3)
                data = encode(line, tolerance)
                if data not in paths_by_data:
                    paths_by_data[data] = len(geometry)
                    geometry.extend(data)
                group.append(paths_by_data[data])
            count = len(group)
            # A combined forecast area often contains the same paths as a smaller area.
            start = next(
                (
                    i
                    for i in range(len(references) - count + 1)
                    if references[i] == group[0] and references[i : i + count] == group
                ),
                len(references),
            )
            if start == len(references):
                references.extend(group)
            assert 0 < count <= 255
            offsets[key] = start, count
        index.append((name, hazard, *offsets[key]))
local_governments = re.findall(
    r'\{(\d+)ULL, "([^"]+)"\}', tables.split("kLocalGovernment[] = {")[1].split("};")[0]
)
municipality_points = []
for code, _ in local_governments:
    lines = areas.get((8, int(code)), [])
    if not lines:
        municipality_points.extend((32767, 32767))
        continue
    x, y = centroid(lines)
    assert -32768 <= x < 32767 and -32768 <= y < 32767, (code, x, y)
    municipality_points.extend((x, y))
assert len(geometry) < 65536 and len(references) < 65536
print(
    len(index),
    "regions,",
    2 * (len(geometry) + len(references)),
    "geometry and reference bytes,",
    sum(point != 32767 for point in municipality_points) // 2,
    "municipality points,",
    len(municipality_points) * 2,
    "point bytes",
)
with (ui / "source/graphics/map/QzssRegionData.h").open(
    "w", encoding="utf8", newline="\n"
) as out:
    out.write(
        """// Generated by tools/generate_qzss_regions.py. Coordinates in 0.001 degrees relative to 136E, 35N.
// 気象庁「予報区等GISデータ」加工 https://www.data.jma.go.jp/developer/gis.html
// 国土数値情報河川データセット（NII作成）「国土数値情報」（国土交通省）を加工（非商用）
// https://geoshape.ex.nii.ac.jp/river/index.html.ja
#pragma once
#include <cstdint>
namespace QzssMap {
struct Region { const char *name; uint8_t hazard, count; uint16_t start; };
inline constexpr Region regions[] = {
"""
    )
    for name, hazard, start, count in index:
        out.write(f'    {{"{name}", {hazard}, {count}, {start}}},\n')
    for name, values in [("pathOffsets", references), ("paths", geometry)]:
        out.write("};\ninline constexpr uint16_t " + name + "[] = {\n")
        for i in range(0, len(values), 20):
            out.write("    " + ",".join(map(str, values[i : i + 20])) + ",\n")
    out.write("};\ninline constexpr int16_t municipalityPoints[] = {\n")
    for i in range(0, len(municipality_points), 20):
        out.write("    " + ",".join(map(str, municipality_points[i : i + 20])) + ",\n")
    out.write("};\n} // namespace QzssMap\n")
