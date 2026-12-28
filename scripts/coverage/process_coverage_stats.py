#!/usr/bin/env python3
#
# If not stated otherwise in this file or this component's license file the
# following copyright and licenses apply:
#
# Copyright 2026 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
#
"""Compare lcov --summary output of a PR with its base branch and write a PR comment body."""

import re
import sys


def parse_statistics(file_path):
    """Return (lines %, functions %) from an lcov --summary file, or None if unavailable."""
    try:
        with open(file_path, "r", encoding="utf-8") as stats_file:
            text = stats_file.read()
    except OSError:
        return None
    lines = re.search(r"lines\.+:\s*([0-9.]+)%", text)
    functions = re.search(r"functions\.+:\s*([0-9.]+)%", text)
    if not lines or not functions:
        return None
    return float(lines.group(1)), float(functions.group(1))


def describe(name, base, current):
    if base is None:
        return f"{name} coverage is: {current}%\n"
    if current < base:
        return f"WARNING: {name} coverage decreased from: {base}% to {current}%\n"
    if current > base:
        return f"{name} coverage improved from: {base}% to {current}%\n"
    return f"{name} coverage stays unchanged and is: {current}%\n"


def main():
    if len(sys.argv) < 4:
        sys.exit("Usage: process_coverage_stats.py <base_stats> <current_stats> <output_file>")
    base = parse_statistics(sys.argv[1])
    current = parse_statistics(sys.argv[2])
    if current is None:
        body = "Coverage statistics of your commit: not available (coverage report was not generated)\n"
    else:
        body = "Coverage statistics of your commit:\n"
        body += describe("Lines", base[0] if base else None, current[0])
        body += describe("Functions", base[1] if base else None, current[1])
        if base is None:
            body += "(No base branch coverage available for comparison)\n"
    with open(sys.argv[3], "w", encoding="utf-8") as output_file:
        output_file.write(body)
    print(body)


if __name__ == "__main__":
    main()
