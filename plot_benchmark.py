import argparse
import math
import statistics
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter, MultipleLocator


TRIALS = 10
STUDENT_95 = 2.262157163  # Двусторонний интервал, 9 степеней свободы.
INSERTION = "Прямое включение"
MERGE = "Слияние"
BLUE = "#2456A6"
ORANGE = "#B84E24"


def read_measurements(path):
    groups = {"small": {}, "large": {}}
    with path.open(encoding="utf-8") as file:
        rows = (line.split() for line in file if line.strip() and not line.startswith("#"))
        if next(rows, []) != ["group", "size", "trial", "insertion_seconds", "merge_seconds"]:
            raise ValueError("ожидался файл бенчмарка с отдельной строкой для каждого замера")

        for group, size_text, trial_text, insertion_text, merge_text in rows:
            size, trial = int(size_text), int(trial_text)
            times = float(insertion_text), float(merge_text)
            if group not in groups or size < 1 or not 1 <= trial <= TRIALS:
                raise ValueError("некорректная группа, размер стека или номер повтора")
            if not all(math.isfinite(value) and value >= 0 for value in times):
                raise ValueError("время замера должно быть конечным и неотрицательным")
            sample = groups[group].setdefault(size, {})
            if trial in sample:
                raise ValueError(f"повторный замер {trial} для группы {group} и N = {size}")
            sample[trial] = times

    for group, sizes in groups.items():
        if len(sizes) < 6:
            raise ValueError(f"для группы {group} нужны минимум шесть размеров")
        if any(len(sample) != TRIALS for sample in sizes.values()):
            raise ValueError(f"для каждого размера в группе {group} нужны {TRIALS} замеров")
        ordered = sorted(sizes)
        if len({b - a for a, b in zip(ordered, ordered[1:])}) != 1:
            raise ValueError(f"в группе {group} размеры должны идти с постоянным шагом")
    return groups


def least_squares(sizes, means, leading_term):
    # Подбираем два неотрицательных коэффициента для заданных слагаемых.
    leading = [leading_term(size) for size in sizes]
    aa = math.fsum(x * x for x in leading)
    ab = math.fsum(x * size for x, size in zip(leading, sizes))
    bb = math.fsum(size * size for size in sizes)
    ay = math.fsum(x * y for x, y in zip(leading, means))
    by = math.fsum(size * y for size, y in zip(sizes, means))
    determinant = aa * bb - ab * ab
    a = (ay * bb - by * ab) / determinant
    b = (aa * by - ab * ay) / determinant
    if a >= 0 and b >= 0:
        return a, b

    # Если решение вышло за границу, проверяем варианты с одним нулевым коэффициентом.
    candidates = ((ay / aa, 0.0), (0.0, by / bb))
    return min(candidates, key=lambda fit: math.fsum((fit[0] * x + fit[1] * size - y) ** 2 for x, size, y in zip(leading, sizes, means)))


def leader_interval(measurements):
    sizes = sorted(measurements)
    leaders = []
    for size in sizes:
        differences = [insertion - merge for insertion, merge in measurements[size].values()]
        mean = statistics.mean(differences)
        margin = STUDENT_95 * statistics.stdev(differences) / math.sqrt(len(differences))
        leader = None
        if mean + margin < 0:
            leader = INSERTION
        elif mean - margin > 0:
            leader = MERGE
        leaders.append(leader)

    left_leader, right_leader = leaders[0], leaders[-1]
    if left_leader is None or right_leader is None or left_leader == right_leader:
        return None

    # Берём границы участков, где преимущество подтверждено на каждом замеренном размере.
    left = next(index for index, leader in enumerate(leaders) if leader != left_leader) - 1
    right = next(index for index in reversed(range(len(leaders))) if leaders[index] != right_leader) + 1
    return sizes[left], sizes[right]


def summarize(sizes, scale):
    points = []
    for size, trials in sorted(sizes.items()):
        insertion, merge = zip(*trials.values())
        insertion_ci = STUDENT_95 * statistics.stdev(insertion) / math.sqrt(len(insertion))
        merge_ci = STUDENT_95 * statistics.stdev(merge) / math.sqrt(len(merge))
        points.append((size, statistics.mean(insertion) * scale, insertion_ci * scale, statistics.mean(merge) * scale, merge_ci * scale))
    return points


def format_axis(axis, title, unit, x_step=None):
    axis.set_title(title, fontsize=12, fontweight="bold", loc="left")
    axis.set_xlabel("Количество элементов")
    axis.set_ylabel(f"Среднее время, {unit}")
    axis.set_axisbelow(True)
    axis.grid(True, which="major", color="#DCE3EA", linewidth=0.8)
    axis.spines[["top", "right"]].set_visible(False)
    axis.xaxis.set_major_formatter(FuncFormatter(lambda value, _: f"{value:,.0f}".replace(",", " ")))
    if x_step is not None:
        axis.xaxis.set_major_locator(MultipleLocator(x_step))


def plot_measurements(axis, sizes, means, errors, name, color, marker):
    return axis.errorbar(sizes, means, yerr=errors, fmt=f"{marker}-", color=color, linewidth=1.6, markersize=4, capsize=3, elinewidth=1, label=name)


def draw(groups, output):
    small_points = summarize(groups["small"], 1_000_000)
    large_points = summarize(groups["large"], 1_000)
    small_sizes, small_insertion, small_insertion_ci, small_merge, small_merge_ci = zip(*small_points)
    sizes, insertion, insertion_ci, merge, merge_ci = zip(*large_points)

    a, b = least_squares(sizes, insertion, lambda size: size ** 2)
    c, d = least_squares(sizes, merge, lambda size: size * math.log2(size))
    curve_sizes = [sizes[0] + (sizes[-1] - sizes[0]) * index / 200 for index in range(201)]
    insertion_fit = [a * size ** 2 + b * size for size in curve_sizes]
    merge_fit = [c * size * math.log2(size) + d * size for size in curve_sizes]

    figure, axes = plt.subplots(2, 2, figsize=(14, 9), layout="constrained")
    figure.set_facecolor("#F4F7FA")
    figure.suptitle("Время сортировки стека", fontsize=18, fontweight="bold")
    insertion_axis, merge_axis, compare_axis, small_axis = axes.flat

    for axis, title, means, errors, fit, name, color, marker, formula in (
        (insertion_axis, "Большие стеки · прямое включение", insertion, insertion_ci, insertion_fit, INSERTION, BLUE, "o", "Модель a·N² + b·N"),
        (merge_axis, "Большие стеки · слияние", merge, merge_ci, merge_fit, MERGE, ORANGE, "s", "Модель c·N·log₂(N) + d·N"),
    ):
        format_axis(axis, title, "мс", x_step=2000)
        measured = plot_measurements(axis, sizes, means, errors, name, color, marker)
        model, = axis.plot(curve_sizes, fit, "--", color=color, linewidth=1.5, label=formula)
        axis.set_ylim(bottom=min(0, *(mean - error for mean, error in zip(means, errors))))
        axis.legend(handles=[measured, model], loc="upper left")

    compare_axis.set_yscale("log", nonpositive="mask")
    format_axis(compare_axis, "Большие стеки · линейный размер, логарифмическое время", "мс", x_step=2000)
    compare_axis.grid(True, which="minor", axis="y", color="#EDF1F5", linewidth=0.6)
    insertion_measured = plot_measurements(compare_axis, sizes, insertion, insertion_ci, INSERTION, BLUE, "o")
    merge_measured = plot_measurements(compare_axis, sizes, merge, merge_ci, MERGE, ORANGE, "s")
    insertion_model, = compare_axis.plot(curve_sizes, insertion_fit, "--", color=BLUE, linewidth=1.5, label="Модель включения")
    merge_model, = compare_axis.plot(curve_sizes, merge_fit, "--", color=ORANGE, linewidth=1.5, label="Модель слияния")
    compare_axis.set_xlim(0, (sizes[-1] // 2000 + 1) * 2000)
    compare_axis.legend(handles=[insertion_measured, merge_measured, insertion_model, merge_model], loc="upper left")

    format_axis(small_axis, "Малые стеки · интервал смены лидера", "мкс", x_step=10)
    small_insertion_measured = plot_measurements(small_axis, small_sizes, small_insertion, small_insertion_ci, INSERTION, BLUE, "o")
    small_merge_measured = plot_measurements(small_axis, small_sizes, small_merge, small_merge_ci, MERGE, ORANGE, "s")
    small_axis.set_ylim(bottom=min(0, *(mean - error for mean, error in zip(small_insertion + small_merge, small_insertion_ci + small_merge_ci))))
    legend = [small_insertion_measured, small_merge_measured]
    interval = leader_interval(groups["small"])
    if interval is not None:
        left, right = interval
        band = small_axis.axvspan(left, right, color="#8C79B8", alpha=0.20, zorder=0, label=f"Интервал смены · {left}–{right} элементов")
        for boundary in interval:
            small_axis.axvline(boundary, color="#695792", linestyle=":", linewidth=1.2)
        legend.append(band)
    else:
        small_axis.text(0.03, 0.78, "Устойчивая смена лидера не подтверждена", transform=small_axis.transAxes, fontsize=9)
    small_axis.legend(handles=legend, loc="upper left")

    figure.supxlabel("Точки — среднее из 10 замеров. Усы — 95%-й доверительный интервал среднего.", fontsize=10, color="#394757")
    figure.savefig(output, dpi=160)
    plt.close(figure)


def main():
    parser = argparse.ArgumentParser(description="Сравнение сортировок стека на четырёх графиках.")
    parser.add_argument("input", type=Path, nargs="?", default=Path("benchmark.txt"))
    parser.add_argument("output", type=Path, nargs="?", default=Path("benchmark.png"))
    args = parser.parse_args()
    try:
        draw(read_measurements(args.input), args.output)
    except (OSError, ValueError) as error:
        parser.exit(1, f"Ошибка построения графиков: {error}\n")


if __name__ == "__main__":
    main()


