import argparse
import math
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import EngFormatter, MaxNLocator


def read_measurements(path):
    groups = {"small": [], "large": []}
    with path.open(encoding="utf-8") as file:
        rows = (line.split() for line in file if line.strip() and not line.startswith("#"))
        if next(rows, []) != ["group", "size", "insertion_seconds", "merge_seconds"]:
            raise ValueError("неверный заголовок файла замеров")

        for group, size_text, insertion_text, merge_text in rows:
            if group not in groups:
                raise ValueError(f"неизвестная группа {group!r}")
            size = int(size_text)
            insertion = float(insertion_text)
            merge = float(merge_text)
            if size <= 0 or not all(math.isfinite(t) and t > 0 for t in (insertion, merge)):
                raise ValueError("размер стека и времена должны быть положительными")
            groups[group].append((size, insertion, merge))

    for group, points in groups.items():
        if len({size for size, *_ in points}) < 6:
            raise ValueError(f"для группы {group!r} нужны минимум шесть разных размеров")
        points.sort()
    return groups


def crossover_points(points):
    crossings = []
    previous = None
    last_tie = None
    for size, insertion, merge in points:
        gap = insertion - merge
        if gap == 0:
            last_tie = (size, insertion)
            continue

        if previous is not None:
            prev_size, prev_insertion, prev_gap = previous
            if (prev_gap < 0) != (gap < 0):
                if last_tie is not None:
                    crossings.append(last_tie)
                else:
                    fraction = prev_gap / (prev_gap - gap)
                    crossings.append((prev_size + fraction * (size - prev_size), prev_insertion + fraction * (insertion - prev_insertion)))

        previous = (size, insertion, gap)
        last_tie = None
    return crossings


def label_crossovers(axis, crossings, measured_points):
    if not crossings:
        insertion_wins = any(insertion < merge for _, insertion, merge in measured_points)
        merge_wins = any(merge < insertion for _, insertion, merge in measured_points)
        tied = any(insertion == merge for _, insertion, merge in measured_points)
        if not (insertion_wins or merge_wins):
            message = "Замеренные времена совпадают"
        else:
            faster = "Прямое включение" if insertion_wins else "Слияние"
            message = f"{faster} быстрее" + (" или наравне" if tied else " во всём диапазоне")
        axis.text(0.03, 0.79, message, transform=axis.transAxes, fontsize=9)
        return

    formatter = EngFormatter(unit="s", places=2, sep=" ")
    left, right = axis.get_xlim()
    midpoint = math.sqrt(left * right) if axis.get_xscale() == "log" else (left + right) / 2
    for index, (size, time) in enumerate(crossings):
        x_text = f"{size:.2f}".rstrip("0").rstrip(".").replace(".", ",")
        y_text = formatter(time).replace(".", ",")
        axis.plot(size, time, "D", color="#222222", markersize=5, zorder=5, clip_on=False)

        # Для точек в правой половине размещаем подпись слева.
        right_half = size > midpoint
        axis.annotate(f"N ≈ {x_text}\nt ≈ {y_text}", xy=(size, time), xytext=(-14 if right_half else 14, 24 + 24 * (index % 2)), textcoords="offset points", ha="right" if right_half else "left", va="bottom", fontsize=9, bbox={"boxstyle": "round,pad=0.25", "fc": "white", "ec": "#aaaaaa"}, arrowprops={"arrowstyle": "-", "color": "#444444"}, zorder=6)


def draw(groups, output):
    figure, axes = plt.subplots(2, 2, figsize=(12, 8), layout="constrained")
    figure.suptitle("Время сортировки стека", fontsize=17)

    for row, (group, title) in enumerate((("small", "Малые стеки"), ("large", "Большие стеки"))):
        points = groups[group]
        crossings = crossover_points(points)
        measured_sizes = {size for size, _, _ in points}

        # На обеих шкалах используем одну точку пересечения. Обычные маркеры ставим в точках замеров.
        curve = sorted(points + [(size, time, time) for size, time in crossings if size not in measured_sizes])
        sizes, insertion, merge = zip(*curve)
        markers = [index for index, size in enumerate(sizes) if size in measured_sizes]

        for column, scale in enumerate(("linear", "log")):
            axis = axes[row, column]
            scale_label = "линейные оси" if scale == "linear" else "логарифмические оси"
            axis.set_title(f"{title} · {scale_label}")
            axis.set_xscale(scale)
            axis.set_yscale(scale)
            axis.plot(sizes, insertion, "o-", markevery=markers, color="#2456a6", label="Прямое включение")
            axis.plot(sizes, merge, "s-", markevery=markers, color="#b84e24", label="Слияние")
            axis.set_xlabel("Число элементов")
            axis.set_ylabel("Среднее время")
            axis.yaxis.set_major_formatter(EngFormatter(unit="s", sep=" "))
            axis.grid(True, which="major", alpha=0.25)
            axis.legend(loc="upper left")
            if scale == "linear":
                axis.set_ylim(bottom=0)
                axis.xaxis.set_major_locator(MaxNLocator(integer=True))
            label_crossovers(axis, crossings, points)

    figure.savefig(output, dpi=160)
    plt.close(figure)


def main():
    parser = argparse.ArgumentParser(description="Четыре графика сравнения сортировок стека.")
    parser.add_argument("input", type=Path, nargs="?", default=Path("benchmark.txt"))
    parser.add_argument("output", type=Path, nargs="?", default=Path("benchmark.png"))
    args = parser.parse_args()
    try:
        draw(read_measurements(args.input), args.output)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Ошибка построения графиков: {error}\n")


if __name__ == "__main__":
    main()
