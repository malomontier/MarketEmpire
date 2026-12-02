"""Statistiques de trame et de passes GPU d'une capture CSVProfiler Unreal."""

import argparse
import csv
import json
import math
import re
import statistics
from pathlib import Path


TIMERS = ('FrameTime', 'GPUTime', 'GameThreadTime', 'RenderThreadTime', 'RHIThreadTime')
MEMORY = ('PhysicalUsedMB', 'GPUMem/LocalUsedMB', 'GPUMem/LocalBudgetMB')


def percentile(ordered, fraction):
    offset = fraction * (len(ordered) - 1)
    lower = math.floor(offset)
    upper = math.ceil(offset)
    return ordered[lower] + (ordered[upper] - ordered[lower]) * (offset - lower)


def summarize(series):
    ordered = sorted(series)
    return {
        'samples': len(ordered),
        'mean': statistics.fmean(ordered),
        'median': statistics.median(ordered),
        'p95': percentile(ordered, 0.95),
        'p99': percentile(ordered, 0.99),
        'max': ordered[-1],
    }


def read_window(path, start, duration):
    with path.open(newline='', encoding='utf-8-sig') as source:
        rows = csv.reader(source)
        initial_header = next(rows, [])
        if not initial_header:
            raise ValueError(f'{path} est vide')
        # Le CSVProfiler ajoute des séries en cours de capture. Leurs noms arrivent
        # dans l'en-tête final, les lignes antérieures restent plus courtes.
        header = initial_header
        for row in rows:
            if row[:len(initial_header)] == initial_header:
                header = row
        if 'FrameTime' not in header:
            raise ValueError(f'{path} ne contient pas la colonne FrameTime')
        source.seek(0)
        rows = csv.reader(source)
        next(rows)
        columns = {name: i for i, name in enumerate(header)
                   if name in TIMERS + MEMORY or re.match(r'^GPU\d*/', name)}
        data = {name: [] for name in columns}
        elapsed = 0.0
        ignored = 0
        for line_num, row in enumerate(rows, start=2):
            if not row or row[:len(initial_header)] == initial_header or row[0].startswith('[HasHeaderRowAtEnd]'):
                continue
            if not len(initial_header) <= len(row) <= len(header):
                raise ValueError(f'{path}, ligne {line_num}, nombre de colonnes inattendu')
            frame_column = columns['FrameTime']
            frame = float(row[frame_column] or 0) if frame_column < len(row) else 0
            if not math.isfinite(frame) or frame <= 0:
                ignored += 1
                continue
            frame_start = elapsed
            elapsed += frame / 1000
            if frame_start < start or (duration is not None and frame_start >= start + duration):
                continue
            for name, i in columns.items():
                if i < len(row) and row[i]:
                    value = float(row[i])
                    # Les totaux et budgets à zéro sont indisponibles en début de capture.
                    if math.isfinite(value) and (value > 0 or (value == 0 and '/' in name and name not in MEMORY)):
                        data[name].append(value)
    if not data['FrameTime']:
        raise ValueError('Aucune trame dans la fenêtre demandée')
    return data, ignored


def analyze(path, start, duration, cap_fps):
    data, invalid_count = read_window(path, start, duration)
    frames = sorted(data['FrameTime'])
    count = len(frames)
    slow_count = math.ceil(count / 100)
    over_budget = sum(t > 1000 / 60 for t in frames)
    frame_stats = summarize(frames)
    report = {
        'source': str(path),
        'window_start_s': start,
        'recorded_window_s': sum(frames) / 1000,
        'frames': count,
        'invalid_frame_rows_in_file': invalid_count,
        'declared_fps_cap': cap_fps,
        'mean_fps': 1000 / frame_stats['mean'],
        'median_fps': 1000 / frame_stats['median'],
        'fps_at_p99_frame_ms': 1000 / frame_stats['p99'],
        'one_percent_low_fps': 1000 / statistics.fmean(frames[-slow_count:]),
        'one_percent_low_frame_count': slow_count,
        'frames_over_60fps_budget': over_budget,
        'frames_within_60fps_budget_pct': 100 * (count - over_budget) / count,
        'timings_ms': {name: summarize(data[name]) for name in TIMERS if data.get(name)},
        'memory_mib': {name: summarize(data[name]) for name in MEMORY if data.get(name)},
        'gpu_passes_ms': {name: summarize(values) for name, values in data.items()
                          if re.match(r'^GPU\d*/', name) and values},
    }
    if cap_fps and cap_fps > 0:
        cap_ms = 1000 / cap_fps
        report['frames_within_2pct_of_cap_interval_pct'] = 100 * sum(
            abs(t - cap_ms) <= cap_ms * 0.02 for t in frames) / count
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('csv', type=Path)
    parser.add_argument('--start-s', type=float, default=0, help='Début de fenêtre par instant de début de trame')
    parser.add_argument('--duration-s', type=float, help='Durée de la fenêtre en secondes')
    parser.add_argument('--cap-fps', type=float, help='Plafond vérifié pour ce run, 0 pour débridé')
    args = parser.parse_args()
    if args.start_s < 0 or (args.duration_s is not None and args.duration_s <= 0) or (
            args.cap_fps is not None and args.cap_fps < 0):
        parser.error('Vérifier la fenêtre et le plafond demandés')
    try:
        print(json.dumps(analyze(args.csv, args.start_s, args.duration_s, args.cap_fps),
                         indent=2, ensure_ascii=False, allow_nan=False))
    except (OSError, ValueError) as error:
        parser.exit(1, f'{error}\n')
