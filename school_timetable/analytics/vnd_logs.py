"""Analyze C++ VND SUMMARY lines without running or importing the C++ solver."""

import argparse
from collections import defaultdict
import csv
from dataclasses import dataclass
import json
import math
from pathlib import Path
import re
from typing import Iterable, Mapping


@dataclass(frozen=True)
class NeighborhoodUse:
    name: str
    runs: int
    avg_s: float
    avg_gain: float
    improve_share: float
    improving_runs: int | None


@dataclass(frozen=True)
class VndCall:
    source: str
    line_number: int
    run_id: str
    iteration: int | None
    total_s: float
    objective_before: float
    objective_after: float
    potential_before: float
    potential_after: float
    neighborhoods: tuple[NeighborhoodUse, ...]
    policy: str = ""
    weight_s: float | None = None


def _fields(tokens: Iterable[str]) -> dict[str, str]:
    result = {}
    for token in tokens:
        key, separator, value = token.partition("=")
        if not separator or not key or not value or key in result:
            raise ValueError(f"invalid or duplicate field: {token}")
        result[key] = value
    return result


def _number(fields: Mapping[str, str], name: str) -> float:
    try:
        value = float(fields[name])
    except (KeyError, ValueError) as error:
        raise ValueError(f"missing or invalid number: {name}") from error
    if not math.isfinite(value):
        raise ValueError(f"non-finite number: {name}")
    return value


def parse_summary(line: str, *, source: str = "", line_number: int = 1) -> VndCall | None:
    """Return None for unrelated output; reject incomplete/invalid SUMMARY lines."""
    marker = "[VND] SUMMARY"
    offset = line.find(marker)
    if offset < 0:
        return None
    values = _fields(line[offset + len(marker):].split())
    total = _number(values, "total_s")
    if total < 0:
        raise ValueError("negative VND time")
    before, after = (_number(values, f"objective_{suffix}") for suffix in ("before", "after"))
    pot_before, pot_after = (_number(values, f"potential_{suffix}") for suffix in ("before", "after"))
    for key, expected in (("objective_delta", after - before), ("potential_delta", pot_after - pot_before)):
        if key in values and not math.isclose(_number(values, key), expected, rel_tol=1e-10, abs_tol=1e-9):
            raise ValueError(f"inconsistent {key}")
    neighborhoods = []
    for name, text in values.items():
        if not text.startswith("{"):
            continue
        if not text.endswith("}"):
            raise ValueError(f"incomplete neighborhood: {name}")
        fields = _fields(text[1:-1].split(","))
        try:
            runs = int(fields["runs"])
        except (KeyError, ValueError) as error:
            raise ValueError(f"invalid runs for {name}") from error
        avg_s, avg_gain, share = (_number(fields, field) for field in ("avg_s", "avg_gain", "improve_share"))
        if runs < 0 or avg_s < 0 or not 0 <= share <= 1:
            raise ValueError(f"invalid neighborhood statistics: {name}")
        successes = None
        if "improving_runs" in fields:
            try:
                successes = int(fields["improving_runs"])
            except ValueError as error:
                raise ValueError(f"invalid improving_runs for {name}") from error
            if not 0 <= successes <= runs or (runs and abs(successes / runs - share) > 5.01e-7):
                raise ValueError(f"inconsistent improving_runs for {name}")
        elif runs and runs < 1_000_000:
            # Legacy summaries rounded the share to six decimals. Below this
            # count the nearest integer is unique; larger counts stay estimates.
            nearest = round(runs * share)
            if abs(nearest - runs * share) <= runs * 5e-7 + 1e-9:
                successes = nearest
        if runs:
            neighborhoods.append(NeighborhoodUse(name, runs, avg_s, avg_gain, share, successes))
    prefix = line[:offset]
    run = re.search(r"(?:^|\s)run_id=([^\s]+)", prefix)
    iteration = re.search(r"(?:^|\s)iteration=(\d+)", prefix)
    weight_s = _number(values, "weight_s") if "weight_s" in values else None
    if weight_s is not None and weight_s < 0:
        raise ValueError("negative weight time")
    return VndCall(source, line_number, run.group(1) if run else "",
                   int(iteration.group(1)) if iteration else None, total, before, after,
                   pot_before, pot_after, tuple(neighborhoods), values.get("policy", ""),
                   weight_s)


def _vnd_profiles(profile: Mapping) -> Iterable[tuple[int, Mapping]]:
    """Initial VND is iteration zero; ordinary VNS attempts retain their indices."""
    vns = profile.get("vns", {})
    if vns.get("initial_vnd") is not None:
        yield 0, vns["initial_vnd"]
    for number, iteration in enumerate(vns.get("iterations", []), start=1):
        yield number, iteration.get("vnd", {})


def logs_from_profile(profile: Mapping | None, *, run_id: str = "") -> list[str]:
    """Extract the original C++ text retained in a serialized optional profile."""
    if not profile:
        return []
    result = []
    for number, vnd in _vnd_profiles(profile):
        line = vnd.get("summary_log", "")
        if line:
            prefix = f"run_id={run_id} " if run_id else ""
            result.append(f"{prefix}iteration={number} {line}")
    return result


def _csv(path: Path, columns: list[str], rows: Iterable[dict]) -> None:
    with path.open("w", newline="", encoding="utf-8") as stream:
        writer = csv.DictWriter(stream, columns, extrasaction="ignore")
        writer.writeheader()
        writer.writerows(rows)


def _transition_reports(profiles: Iterable[tuple[str, Mapping | None]], output: Path) -> dict:
    transitions = []
    grouped = {}
    for run_id, profile in profiles:
        if not profile:
            continue
        for number, vnd in _vnd_profiles(profile):
            metadata = dict(run_id=run_id, iteration=number, policy=vnd.get("policy") or "")
            for item in vnd.get("transitions", ()):
                row = dict(metadata, **item)
                transitions.append(row)
                key = (metadata["policy"], item["from_name"], item["from_improved"], item["to"])
                if key not in grouped:
                    grouped[key] = dict(policy=key[0], from_name=key[1], from_improved=key[2], to=key[3],
                                        runs=0, improving_runs=0, seconds=0.0, objective_gain=0.0,
                                        realized_objective_gain=0.0)
                for field in ("runs", "improving_runs", "seconds", "objective_gain", "realized_objective_gain"):
                    grouped[key][field] += item[field]
    totals = list(grouped.values())
    for row in totals:
        row["mean_seconds"] = row["seconds"] / row["runs"] if row["runs"] else None
        row["improve_share"] = row["improving_runs"] / row["runs"] if row["runs"] else None
    fields = ["policy", "from_name", "from_improved", "to", "runs", "improving_runs", "seconds",
              "objective_gain", "realized_objective_gain"]
    _csv(output / "vnd_transitions.csv", ["run_id", "iteration", *fields], transitions)
    _csv(output / "vnd_transition_summary.csv", [*fields, "mean_seconds", "improve_share"], totals)
    return dict(transitions=totals)


def _reports(calls: list[VndCall], errors: list[dict], ignored: int, output: Path,
             profiles: Iterable[tuple[str, Mapping | None]] = ()) -> dict:
    output.mkdir(parents=True, exist_ok=True)
    grouped = defaultdict(list)
    call_rows, pass_rows = [], []
    for number, call in enumerate(calls, start=1):
        search_s = math.fsum(n.runs * n.avg_s for n in call.neighborhoods)
        row = dict(call_id=number, source=call.source, line_number=call.line_number,
                   run_id=call.run_id, iteration=call.iteration, policy=call.policy, total_s=call.total_s,
                   weight_seconds=call.weight_s,
                   objective_before=call.objective_before, objective_after=call.objective_after,
                   objective_delta=call.objective_after - call.objective_before,
                   potential_before=call.potential_before, potential_after=call.potential_after,
                   potential_delta=call.potential_after - call.potential_before,
                   search_seconds_estimate=search_s, other_seconds_estimate=max(0.0, call.total_s - search_s))
        call_rows.append(row)
        for n in call.neighborhoods:
            grouped[(call.policy, n.name)].append(n)
            pass_rows.append(dict(call_id=number, run_id=call.run_id, iteration=call.iteration,
                                  policy=call.policy,
                                  name=n.name, runs=n.runs, improving_runs=n.improving_runs,
                                  avg_s=n.avg_s, avg_gain=n.avg_gain, improve_share=n.improve_share,
                                  seconds_estimate=n.runs * n.avg_s, objective_gain=n.runs * n.avg_gain))
    total_time = math.fsum(c.total_s for c in calls)
    search_time = math.fsum(row["search_seconds_estimate"] for row in call_rows)
    types = []
    for (policy, name), uses in grouped.items():
        runs = sum(n.runs for n in uses)
        time = math.fsum(n.runs * n.avg_s for n in uses)
        gain = math.fsum(n.runs * n.avg_gain for n in uses)
        success_estimate = math.fsum(n.improving_runs if n.improving_runs is not None else n.runs * n.improve_share for n in uses)
        exact_successes = all(n.improving_runs is not None for n in uses)
        types.append(dict(name=name, policy=policy, vnd_calls=len(uses), runs=runs,
                          improving_runs=sum(n.improving_runs for n in uses) if exact_successes else None,
                          improving_runs_estimate=success_estimate, seconds_estimate=time,
                          mean_seconds=time / runs, objective_gain=gain, mean_objective_gain=gain / runs,
                          improve_share=success_estimate / runs,
                          search_time_share=time / search_time if search_time else 0.0,
                          vnd_time_share_estimate=time / total_time if total_time else 0.0,
                          gain_per_second=gain / time if time else None,
                          seconds_per_improvement=time / success_estimate if success_estimate else None))
    types.sort(key=lambda row: (-row["seconds_estimate"], row["name"]))
    summary = dict(vnd_calls=len(calls), total_seconds=total_time, search_seconds_estimate=search_time,
                   weight_seconds=math.fsum(c.weight_s or 0.0 for c in calls),
                   weight_timed_calls=sum(c.weight_s is not None for c in calls),
                   other_seconds_estimate=math.fsum(r["other_seconds_estimate"] for r in call_rows),
                   objective_delta_sum=math.fsum(r["objective_delta"] for r in call_rows),
                   objective_delta_mean=math.fsum(r["objective_delta"] for r in call_rows) / len(calls) if calls else 0.0,
                   potential_delta_sum=math.fsum(r["potential_delta"] for r in call_rows),
                   objective_improving_calls=sum(r["objective_delta"] > 1e-9 for r in call_rows),
                   potential_only_improving_calls=sum(abs(r["objective_delta"]) <= 1e-9 and r["potential_delta"] > 0 for r in call_rows),
                   ignored_lines=ignored, invalid_summary_lines=len(errors), errors=errors, neighborhoods=types)
    summary.update(_transition_reports(profiles, output))
    summary["policies"] = [dict(policy=policy, vnd_calls=sum(c.policy == policy for c in calls),
                                total_seconds=math.fsum(c.total_s for c in calls if c.policy == policy),
                                weight_seconds=math.fsum(c.weight_s or 0 for c in calls if c.policy == policy))
                           for policy in sorted({c.policy for c in calls})]
    _csv(output / "vnd_calls.csv", ["call_id", "source", "line_number", "run_id", "iteration", "policy", "total_s", "weight_seconds",
         "objective_before", "objective_after", "objective_delta", "potential_before", "potential_after", "potential_delta",
         "search_seconds_estimate", "other_seconds_estimate"], call_rows)
    _csv(output / "vnd_passes.csv", ["call_id", "run_id", "iteration", "policy", "name", "runs", "improving_runs",
         "avg_s", "avg_gain", "improve_share", "seconds_estimate", "objective_gain"], pass_rows)
    _csv(output / "vnd_neighborhoods.csv", ["name", "policy", "vnd_calls", "runs", "improving_runs", "improving_runs_estimate",
         "seconds_estimate", "mean_seconds", "objective_gain", "mean_objective_gain", "improve_share", "search_time_share",
         "vnd_time_share_estimate", "gain_per_second", "seconds_per_improvement"], types)
    (output / "vnd_summary.json").write_text(json.dumps(summary, ensure_ascii=False, indent=2, allow_nan=False) + "\n", encoding="utf-8")
    lines = ["# Аналитика VND", "", f"Вызовов VND: {len(calls)}. Общее время: {total_time:.6f} с.",
             f"Сумма изменений цели по вызовам: {summary['objective_delta_sum']:.9g}; потенциала: {summary['potential_delta_sum']:.9g}.",
             f"Вызовов с ростом цели: {summary['objective_improving_calls']}; с равной целью и ростом потенциала: {summary['potential_only_improving_calls']}.",
             "", "| Тип | Проходов | Время, с ≈ | Доля времени поиска | Среднее время, с ≈ | Прирост цели | Средний прирост | Доля успехов |",
             "|---|---:|---:|---:|---:|---:|---:|---:|"]
    for row in types:
        label = f"{row['name']} ({row['policy']})" if row["policy"] else row["name"]
        lines.append(f"| {label} | {row['runs']} | {row['seconds_estimate']:.6f} | {row['search_time_share']:.2%} | "
                     f"{row['mean_seconds']:.6f} | {row['objective_gain']:.9g} | {row['mean_objective_gain']:.9g} | {row['improve_share']:.2%} |")
    if summary["weight_timed_calls"]:
        share = summary["weight_seconds"] / total_time if total_time else 0
        lines += ["", f"Расчёт весов: {summary['weight_seconds']:.6f} с ({share:.2%} общего времени); "
                  f"вызовов с отдельным таймером: {summary['weight_timed_calls']}."]
    if summary["transitions"]:
        lines += ["", "| Политика | Переход | Исход предыдущего | Запусков | Время следующей, с | Доля успехов | Прирост до / после management |",
                  "|---|---|---|---:|---:|---:|---:|"]
        for edge in summary["transitions"]:
            lines.append(f"| {edge['policy']} | {edge['from_name']} → {edge['to']} | "
                         f"{'успех' if edge['from_improved'] else 'отказ'} | {edge['runs']} | {edge['seconds']:.6f} | "
                         f"{edge['improve_share']:.2%} | {edge['objective_gain']:.9g} / {edge['realized_objective_gain']:.9g} |")
    else:
        lines += ["", "Записей переходов нет: они доступны в новых структурированных профилях и не восстанавливаются из SUMMARY."]
    if not calls:
        lines += ["", "Полных SUMMARY-строк нет. Для автоматического сохранения нужен collect_trace=True; старые BEGIN/END не восстанавливаются догадками."]
    if errors:
        lines += ["", f"Некорректных SUMMARY-строк пропущено: {len(errors)}; причины и номера строк сохранены в JSON."]
    lines += ["", "Средние взвешены числом проходов, а не числом вызовов VND. Незапускавшиеся типы исключены.",
              "Время восстановлено из округлённого avg_s, поэтому оно приблизительное. Остаток времени включает management, подготовку и расчёт потенциала; это не отдельный точный таймер management.",
              "Прирост по типам относится к выбранным кандидатам до management. Общий прирост VND включает management. Суммы разных VND-вызовов не являются приростом одной траектории VNS.",
              "Успех включает принятие при лучшем потенциале и равной цели. Эти наблюдения не доказывают эффект отключения окрестности: для этого нужен отдельный сравнительный эксперимент."]
    (output / "report.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return summary


def _parse(lines: Iterable[str], source: str) -> tuple[list[VndCall], list[dict], int]:
    calls, errors, ignored = [], [], 0
    for number, line in enumerate(lines, start=1):
        try:
            call = parse_summary(line, source=source, line_number=number)
            if call is None:
                ignored += 1
            else:
                calls.append(call)
        except ValueError as error:
            errors.append(dict(source=source, line_number=number, message=str(error)))
    return calls, errors, ignored


def analyze_lines(lines: Iterable[str], output_dir: Path, *, save_log: bool = False,
                  profiles: Iterable[tuple[str, Mapping | None]] = ()) -> dict:
    output = Path(output_dir)
    data = list(lines)
    if save_log:
        output.mkdir(parents=True, exist_ok=True)
        (output / "vnd.log").write_text("\n".join(line.rstrip("\r\n") for line in data) + ("\n" if data else ""), encoding="utf-8")
    calls, errors, ignored = _parse(data, str(output / "vnd.log"))
    return _reports(calls, errors, ignored, output, profiles)


def read_log_lines(path: Path) -> list[str]:
    data = Path(path).read_bytes()
    encoding = "utf-16" if data.startswith((b"\xff\xfe", b"\xfe\xff")) else "utf-8-sig"
    return data.decode(encoding, errors="replace").splitlines()


def analyze_files(paths: Iterable[Path], output_dir: Path) -> dict:
    calls, errors, ignored = [], [], 0
    selected = list(map(Path, paths))
    output = Path(output_dir)
    targets = {output / name for name in ("vnd_calls.csv", "vnd_passes.csv", "vnd_neighborhoods.csv",
                                          "vnd_summary.json", "report.md",
                                          "vnd_transitions.csv", "vnd_transition_summary.csv")}
    if {path.resolve() for path in selected} & {path.resolve() for path in targets}:
        raise ValueError("output directory conflicts with an input log; choose a separate directory")
    for path in selected:
        parsed, failed, skipped = _parse(read_log_lines(path), str(path))
        calls.extend(parsed); errors.extend(failed); ignored += skipped
    return _reports(calls, errors, ignored, output)


def main() -> None:
    parser = argparse.ArgumentParser(description="Analyze saved VND SUMMARY lines without running the solver")
    parser.add_argument("logs", nargs="+", type=Path)
    parser.add_argument("--output-dir", type=Path, required=True)
    args = parser.parse_args()
    result = analyze_files(args.logs, args.output_dir)
    print(f"VND calls: {result['vnd_calls']}; invalid summaries: {result['invalid_summary_lines']}; report: {args.output_dir / 'report.md'}")


if __name__ == "__main__":
    main()
