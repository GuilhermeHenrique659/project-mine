"""Report what recent Claude Code sessions on this project cost: time, calls, tokens and an
estimated price, one line per session, with subagents (reviewers, implementer) included.

Reads the session transcripts Claude Code keeps under ~/.claude/projects/<this project>/.

    python tools/session_report.py                # the last 10 sessions
    python tools/session_report.py --last 30
    python tools/session_report.py --since 2026-12-01
    python tools/session_report.py --session dab73017   # one session, with its tool counts

Prices are Anthropic API list prices per 1M tokens and only an estimate: on a subscription
plan the same numbers show how fast the plan's usage goes, not a bill. Cache writes are
priced at the 1-hour rate (2x input), which is what Claude Code uses.
"""

import argparse
import json
import re
import sys
from collections import Counter
from dataclasses import dataclass, field
from datetime import datetime
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# $ per 1M tokens: input, output, cache read. A cache write costs 2x input.
PRICES = {
    "claude-fable-5-2": (8.00, 40.00, 0.20),
    "claude-opus-5-5": (4.00, 20.00, 0.20),
    "claude-sonnet-5-5": (2.00, 10.00, 0.10),
    "claude-haiku-5-5": (0.10, 0.50, 0.01),
}
CACHE_WRITE_FACTOR = 2.0


@dataclass
class Usage:
    calls: int = 0
    input: int = 0
    output: int = 0
    cache_read: int = 0
    cache_write: int = 0
    cost: float = 0.0
    unpriced_models: set = field(default_factory=set)
    models: Counter = field(default_factory=Counter)
    tools: Counter = field(default_factory=Counter)

    def add(self, other: "Usage") -> None:
        self.calls += other.calls
        self.input += other.input
        self.output += other.output
        self.cache_read += other.cache_read
        self.cache_write += other.cache_write
        self.cost += other.cost
        self.unpriced_models |= other.unpriced_models
        self.models += other.models
        self.tools += other.tools


def transcripts_dir() -> Path:
    """Claude Code names a project's folder after its path, every other character a hyphen."""
    return Path.home() / ".claude" / "projects" / re.sub(r"[^A-Za-z0-9]", "-", str(ROOT))


def read_usage(path: Path) -> tuple[Usage, list[str], str]:
    """The usage of one transcript, its timestamps and its first prompt typed by the user."""
    usage, stamps, first_prompt, seen = Usage(), [], "", set()
    for line in path.open(encoding="utf-8"):
        try:
            entry = json.loads(line)
        except json.JSONDecodeError:
            continue
        if entry.get("timestamp"):
            stamps.append(entry["timestamp"])
        message = entry.get("message") or {}
        if entry.get("type") == "user" and not first_prompt:
            first_prompt = prompt_text(message.get("content"))
        if entry.get("type") != "assistant":
            continue
        for block in message.get("content") or []:
            if isinstance(block, dict) and block.get("type") == "tool_use":
                usage.tools[block["name"]] += 1
        if message.get("id") in seen:  # one API call is split over several entries
            continue
        seen.add(message.get("id"))
        add_call(usage, message.get("model", "?"), message.get("usage") or {})
    return usage, stamps, first_prompt


def add_call(usage: Usage, model: str, counts: dict) -> None:
    usage.calls += 1
    usage.models[model] += 1
    tokens = (counts.get("input_tokens", 0), counts.get("output_tokens", 0),
              counts.get("cache_read_input_tokens", 0), counts.get("cache_creation_input_tokens", 0))
    usage.input += tokens[0]
    usage.output += tokens[1]
    usage.cache_read += tokens[2]
    usage.cache_write += tokens[3]
    price = PRICES.get(model)
    if price is None:
        usage.unpriced_models.add(model)
        return
    usage.cost += (tokens[0] * price[0] + tokens[1] * price[1] + tokens[2] * price[2]
                   + tokens[3] * price[0] * CACHE_WRITE_FACTOR) / 1e6


def prompt_text(content) -> str:
    """The user's own words: skips tool results, command wrappers and system notes."""
    if isinstance(content, list):
        content = " ".join(b.get("text", "") for b in content if isinstance(b, dict) and b.get("type") == "text")
    text = (content or "").strip()
    if not text or text.startswith(("<", "Base directory", "[Request interrupted", "# /")):
        return ""
    return " ".join(text.split())


def local(stamp: str) -> datetime:
    return datetime.fromisoformat(stamp.replace("Z", "+00:00")).astimezone()


def session_line(name: str, main: Usage, sub: Usage, stamps: list[str], prompt: str) -> str:
    total = Usage()
    total.add(main)
    total.add(sub)
    start, end = local(min(stamps)), local(max(stamps))
    minutes = int((end - start).total_seconds() // 60)
    duration = f"{minutes // 60}h{minutes % 60:02d}" if minutes >= 60 else f"{minutes}m"
    models = "+".join(sorted({m.replace("claude-", "") for m in total.models if m != "<synthetic>"})) or "-"
    cost = f"${total.cost:6.2f}" + ("*" if total.unpriced_models else " ")
    sub_cost = f"${sub.cost:5.2f}" if sub.calls else "     -"
    return (f"{name[:8]}  {start:%m-%d %H:%M}  {duration:>5}  {total.calls:4}  {total.output / 1e3:7.1f}k"
            f"  {total.cache_read / 1e6:6.1f}M  {total.cache_write / 1e6:5.2f}M  {cost}  {sub_cost}"
            f"  {models:<18}  {prompt[:50]}")


def main() -> int:
    sys.stdout.reconfigure(encoding="utf-8")
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--last", type=int, default=10, help="how many recent sessions (default 10)")
    parser.add_argument("--since", help="only sessions started on or after this date (YYYY-MM-DD)")
    parser.add_argument("--session", help="one session by id prefix, with its tool counts")
    parser.add_argument("--dir", type=Path, default=transcripts_dir(), help="the transcripts folder")
    args = parser.parse_args()

    files = sorted(args.dir.glob("*.jsonl"), key=lambda p: p.stat().st_mtime, reverse=True)
    if args.session:
        files = [f for f in files if f.stem.startswith(args.session)]
    if not files:
        print(f"No sessions found in {args.dir}", file=sys.stderr)
        return 1

    rows, grand = [], Usage()
    for path in files:
        main_usage, stamps, prompt = read_usage(path)
        if not stamps or not main_usage.calls:
            continue
        if args.since and local(min(stamps)).date().isoformat() < args.since:
            continue
        sub_usage = Usage()
        for sub_path in (path.parent / path.stem / "subagents").glob("*.jsonl"):
            sub_usage.add(read_usage(sub_path)[0])
        rows.append((min(stamps), session_line(path.stem, main_usage, sub_usage, stamps, prompt)))
        grand.add(main_usage)
        grand.add(sub_usage)
        if not args.since and not args.session and len(rows) >= args.last:
            break

    print("session   start        time  calls   output  c.read  c.write    est.$   sub.$  models              first prompt")
    for _, line in sorted(rows):
        print(line)
    note = "  (* includes a model with no price in the table)" if grand.unpriced_models else ""
    print(f"total: {len(rows)} sessions, {grand.calls} calls, {grand.output / 1e3:.0f}k output, "
          f"{grand.cache_read / 1e6:.1f}M cache read, {grand.cache_write / 1e6:.2f}M cache write, ~${grand.cost:.2f}{note}")
    if args.session:
        print("tools: " + ", ".join(f"{name} {count}" for name, count in grand.tools.most_common(10)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
