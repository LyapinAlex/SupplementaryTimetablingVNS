"""Matplotlib rendering for timetables and saved solutions."""

from colorsys import hsv_to_rgb
from pathlib import Path
from typing import TYPE_CHECKING

from ..analytics import summarize
from ..rooms import _first_available_lanes, _lessons_by_day, assign_rooms
from ..solver import InitialSolution, SolveResult, _load_solution_with_rooms

if TYPE_CHECKING:
    from matplotlib.figure import Figure


_WEEKDAYS = ("Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun")
_TEACHER_HUE_STEP = 0.618033988749895  # Spread consecutive IDs around the hue wheel.


def _clock_label(slot: int) -> str:
    hour, minute = divmod(9 * 60 + 15 * slot, 60)
    return f"{hour}:{minute:02d}"


def plot_schedule(
    result: InitialSolution | SolveResult | Path | str,
    teacher_id: int | None = None,
    *,
    output_path: Path | str | None = None,
    show_legend: bool = True,
    room_count: int | None = None,
    figsize: tuple[float, float] | None = None,
    dpi: float | None = None,
) -> "Figure":
    """Render a timetable with a fill color for each teacher.

    Day zero is Monday and slot zero is 9:00. All lesson blocks have the same
    width and keep their position when filtering by teacher. Each block shows
    the one-based group number within its course (G), course ID (C), teacher
    ID (T) and number of students (N). The legend shows totals for the full
    solution and can be hidden with ``show_legend=False``.

    Pass a saved JSON path or an in-memory solution. A VNS result supplies
    ``room_count`` by default. Override it to set the number of columns. Set
    ``figsize`` in inches or ``dpi`` for a particular print or raster size.
    Group labels scale with the space available in each block.

    Return a Matplotlib figure and optionally save PNG or SVG to ``output_path``.
    Requires the optional ``visualization`` dependency.
    """
    try:
        from matplotlib.backends.backend_agg import FigureCanvasAgg
        from matplotlib.figure import Figure
        from matplotlib.patches import Patch, Rectangle
        from matplotlib.transforms import ScaledTranslation
    except ImportError as exc:  # pragma: no cover - depends on optional dependency
        raise RuntimeError("Install Matplotlib with python -m pip install matplotlib") from exc

    if isinstance(result, (str, Path)):
        if output_path is not None and Path(result).resolve() == Path(output_path).resolve():
            raise ValueError("the image path must differ from the saved solution")
        solution, saved_rooms = _load_solution_with_rooms(result)
        if room_count is None:
            room_count = saved_rooms
    elif isinstance(result, SolveResult):
        solution = result.solution
        if room_count is None:
            room_count = result.room_count
    else:
        solution = result
    if teacher_id is not None and not any(g.teacher_id == teacher_id for g in solution.groups):
        raise ValueError(f"teacher {teacher_id} has no lessons in this solution")
    by_day = _lessons_by_day(solution)
    days = sorted(by_day)
    # The model's group number k is stored as a zero-based slot within each course.
    block_labels = {
        group.id: (
            f"G{group.penalty_slot + 1} · C{group.course_id}",
            f"T{group.teacher_id} · N{len(group.student_ids)}",
        )
        for group in solution.groups
    }
    day_count = max(by_day, default=0) + 1
    maximum_slot = max(
        (start + group.lesson_length for lessons in by_day.values() for start, group in lessons),
        default=1,
    )

    if room_count is None:
        lanes_by_day = {day: _first_available_lanes(lessons) for day, lessons in by_day.items()}
        lane_count = 1 + max((max(lanes) for lanes in lanes_by_day.values()), default=0)
    else:
        room_assignment = assign_rooms(solution, room_count)
        lanes_by_day = {
            day: [room_assignment.rooms[group.id, day] - 1 for _, group in lessons]
            for day, lessons in by_day.items()
        }
        lane_count = int(room_count)
    lane_width = 1 / lane_count
    block_width = 0.94 * lane_width
    # Keep the archive's standard width even if the last school day is empty.
    figure_width = max(12, day_count * 2, day_count * lane_count * 0.88)
    shortest_lesson = min((group.lesson_length for group in solution.groups), default=1)
    figure_height = max(7, 1.8 + 0.44 * maximum_slot / max(1, shortest_lesson))
    figure_size = (figure_width, figure_height) if figsize is None else figsize
    # A standalone canvas also works in a terminal and leaves the caller's backend intact.
    figure = Figure(figsize=figure_size, dpi=dpi)
    FigureCanvasAgg(figure)
    axis = figure.subplots()

    for day in range(1, day_count):
        axis.axvline(day, color="0.3", linewidth=1)
    axis.set_xlim(0, day_count)
    axis.set_ylim(maximum_slot, 0)
    axis.set_xticks(
        [day + 0.5 for day in range(day_count)],
        [_WEEKDAYS[day % len(_WEEKDAYS)] for day in range(day_count)],
    )
    day_label_pad = 6.0
    if room_count is not None:
        rooms = range(1, lane_count + 1)
        # The middle room and day heading share an x coordinate for odd room counts.
        axis.xaxis.remove_overlapping_locs = False
        axis.set_xticks(
            [day + (room - 0.5) * lane_width for day in range(day_count) for room in rooms],
            [f"R{room}" for _ in range(day_count) for room in rooms],
            minor=True,
        )
        room_width_points = figure.get_figwidth() * 72 / (day_count * lane_count)
        room_label_size = min(9.0, room_width_points / len(f"R{lane_count}"))
        axis.tick_params(
            axis="x", which="minor", top=True, labeltop=True, bottom=False,
            labelbottom=False, length=0, pad=2, labelsize=room_label_size,
        )
        day_label_pad += room_label_size
        for day in range(day_count):
            for lane in range(1, lane_count):
                axis.axvline(day + lane * lane_width, color="0.65", linewidth=0.6, zorder=0.8)
    axis.tick_params(axis="x", top=True, labeltop=True, length=0, pad=day_label_pad)
    slots_per_tick = 1 if maximum_slot <= 12 else 4
    ticks = range(0, maximum_slot + 1, slots_per_tick)
    axis.set_yticks(ticks, [_clock_label(slot) for slot in ticks])
    axis.yaxis.tick_right()
    axis.yaxis.set_label_position("right")
    axis.set_ylabel("Time")
    axis.set_axisbelow(True)
    axis.grid(axis="y", alpha=0.25)
    figure.suptitle("Schedule" if teacher_id is None else f"Teacher {teacher_id} schedule")

    if show_legend:
        summary = summarize(solution)
        labels = (
            f"Accepted students: {summary.accepted_students}",
            f"Groups: {summary.active_groups}",
            f"Objective: {summary.objective:g}",
        )
        legend_transform = axis.transAxes + ScaledTranslation(
            0, (day_label_pad + 16) / 72, figure.dpi_scale_trans,
        )
        key = ("G = Group within course", "C = Course", "T = Teacher", "N = Students")
        separator = "     " if figure.get_figwidth() >= 9 else "\n"
        figure.text(
            0, 1, separator.join(key), transform=legend_transform,
            ha="left", va="bottom", fontsize=9, color="0.25",
        )
        axis.legend(
            handles=[Patch(color="none", label=label) for label in labels],
            loc="lower right", bbox_to_anchor=(1, 1), bbox_transform=legend_transform, borderaxespad=0,
            handlelength=0, handletextpad=0,
            title="Full solution" if teacher_id is not None else None,
        )

    figure.tight_layout()
    # Fit the text in points using the axes size after the headings and legend are laid out.
    points_per_pixel = 72 / figure.dpi
    block_width_points = axis.bbox.width * points_per_pixel * block_width / day_count
    slot_height_points = axis.bbox.height * points_per_pixel / maximum_slot
    label_characters = max((len(line) for pair in block_labels.values() for line in pair), default=1)
    width_limit = block_width_points / (0.7 * label_characters)

    for day in days:
        for (start, group), lane in zip(by_day[day], lanes_by_day[day]):
            if teacher_id is not None and group.teacher_id != teacher_id:
                continue
            center = day + (lane + 0.5) * lane_width
            duration = group.lesson_length
            hue = (group.teacher_id * _TEACHER_HUE_STEP) % 1
            axis.add_patch(Rectangle(
                (center - block_width / 2, start), block_width, duration,
                facecolor=hsv_to_rgb(hue, 0.40, 0.94), edgecolor="0.32", linewidth=0.6,
            ))
            group_course, teacher_size = block_labels[group.id]
            fontsize = min(10.0, width_limit, duration * slot_height_points / 3.2)
            axis.text(
                center, start + duration * 0.32, group_course,
                ha="center", va="center", fontweight="bold", fontsize=fontsize, clip_on=True,
            )
            axis.text(
                center, start + duration * 0.68, teacher_size,
                ha="center", va="center", fontsize=0.95 * fontsize, clip_on=True,
            )

    if output_path is not None:
        output = Path(output_path)
        output.parent.mkdir(parents=True, exist_ok=True)
        figure.savefig(output, dpi=dpi)
    return figure
