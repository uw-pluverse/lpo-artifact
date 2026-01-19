#!/usr/bin/env python3
"""
Analyze results in the rq1_results_lpo folder to understand:
1. For each model, how many benchmarks pass in each round and how many have prompt_history files
2. For each benchmark, how many times each model can make it pass across all rounds
3. For each benchmark, how many times each model can make it pass WITHOUT prompt_history files
"""

import os
import json
from collections import defaultdict
import glob


def analyze_results(
    rq1_results_lpo_path="rq1_results_lpo", benchmark_path="previously_reported"
):
    """
    Analyzes the results in the rq1_results_lpo folder.

    Args:
        rq1_results_lpo_path (str): The path to the rq1_results_lpo directory.
    """
    if not os.path.exists(rq1_results_lpo_path):
        print(f"Error: Directory '{rq1_results_lpo_path}' not found!")
        return

    if not os.path.isdir(benchmark_path):
        print(f"Error: Benchmark directory '{benchmark_path}' not found!")
        return

    # Data structures to collect statistics
    model_stats = defaultdict(
        lambda: defaultdict(lambda: {"passes": 0, "with_prompt_history": 0})
    )
    benchmark_stats = defaultdict(lambda: defaultdict(int))
    benchmark_stats_without_history = defaultdict(lambda: defaultdict(int))

    print(f"Analyzing results in: {os.path.abspath(rq1_results_lpo_path)}")
    print("=" * 80)

    # Find all model directories
    models = [
        d
        for d in os.listdir(rq1_results_lpo_path)
        if os.path.isdir(os.path.join(rq1_results_lpo_path, d))
    ]

    if not models:
        print(f"No model directories found in {rq1_results_lpo_path}")
        return

    print(f"Found models: {', '.join(sorted(models))}")
    print()

    # traverse files in benchmark_path and add each file to benchmark_stats
    benchmark_files = glob.glob(os.path.join(benchmark_path, "*.ll"))
    for benchmark_file in benchmark_files:
        benchmark_name = os.path.basename(benchmark_file)
        # Initialize benchmark stats for each model
        for model in models:
            if os.path.isdir(os.path.join(rq1_results_lpo_path, model)):
                benchmark_stats[benchmark_name][model] = 0
                benchmark_stats_without_history[benchmark_name][model] = 0

    # Analyze each model
    for model in sorted(models):
        model_path = os.path.join(rq1_results_lpo_path, model)

        # Find all round directories for this model
        rounds = [
            r
            for r in os.listdir(model_path)
            if os.path.isdir(os.path.join(model_path, r)) and r.startswith("round")
        ]

        for round_name in sorted(rounds):
            round_path = os.path.join(model_path, round_name)
            found_path = os.path.join(round_path, "found")

            # Check if found folder exists
            if os.path.exists(found_path) and os.path.isdir(found_path):
                # Get all benchmark files in found folder
                benchmark_files = [
                    f
                    for f in os.listdir(found_path)
                    if os.path.isfile(os.path.join(found_path, f))
                    and f.endswith(".orig")
                ]

                model_stats[model][round_name]["passes"] = len(benchmark_files)

                # Count benchmarks with prompt_history files
                prompt_history_count = 0
                for benchmark_file in benchmark_files:
                    benchmark_base = benchmark_file.replace(".orig", "")
                    # Look for prompt_history file in the round directory (not in found folder)
                    prompt_history_file = os.path.join(
                        found_path, f"{benchmark_base}_prompt_history.txt"
                    )
                    has_prompt_history = os.path.exists(prompt_history_file)

                    if has_prompt_history:
                        prompt_history_count += 1

                    # Update benchmark statistics
                    benchmark_name = benchmark_file.replace(".orig", "")
                    benchmark_stats[benchmark_name][model] += 1

                    # Track benchmarks solved without prompt_history
                    if not has_prompt_history:
                        benchmark_stats_without_history[benchmark_name][model] += 1

                model_stats[model][round_name]["with_prompt_history"] = (
                    prompt_history_count
                )

    # Print Model Statistics
    print("MODEL STATISTICS")
    print("=" * 80)

    for model in sorted(model_stats.keys()):
        print(f"\n📊 Model: {model}")
        print("-" * 40)

        total_passes = 0
        total_with_history = 0

        for round_name in sorted(model_stats[model].keys()):
            stats = model_stats[model][round_name]
            passes = stats["passes"]
            with_history = stats["with_prompt_history"]

            print(
                f"  {round_name:8}: {passes:3d} passes, {with_history:3d} with prompt_history"
            )
            total_passes += passes
            total_with_history += with_history

        print(
            f"  {'TOTAL':8}: {total_passes:3d} passes, {total_with_history:3d} with prompt_history"
        )

    # Print Benchmark Statistics (All Solutions)
    print(f"\n\nBENCHMARK STATISTICS - ALL SOLUTIONS")
    print("=" * 80)
    print(
        "(Shows how many times each benchmark was successfully solved by each model across all 5 rounds)"
    )
    print()

    if not benchmark_stats:
        print("No benchmarks found in any 'found' folders.")
        return

    # Create a summary table for all solutions
    all_models = sorted(
        set(
            model
            for benchmark_models in benchmark_stats.values()
            for model in benchmark_models.keys()
        )
    )

    print(
        f"{'Benchmark':<30} | "
        + " | ".join(f"{model:>12}" for model in all_models)
        + " | Total"
    )
    print("-" * (32 + len(all_models) * 15 + 8))

    benchmark_totals = {}
    model_totals = {model: 0 for model in all_models}

    for benchmark in sorted(benchmark_stats.keys()):
        row = f"{benchmark:<30} | "
        benchmark_total = 0

        for model in all_models:
            count = benchmark_stats[benchmark].get(model, 0)
            row += f"{count:>12} | "
            benchmark_total += count
            model_totals[model] += count

        row += f"{benchmark_total:>5}"
        print(row)
        benchmark_totals[benchmark] = benchmark_total

    # Print totals row
    print("-" * (32 + len(all_models) * 15 + 8))
    total_row = f"{'TOTAL':<30} | "
    grand_total = 0

    for model in all_models:
        total_row += f"{model_totals[model]:>12} | "
        grand_total += model_totals[model]

    total_row += f"{grand_total:>5}"
    print(total_row)

    # Print Benchmark Statistics (Without Prompt History)
    print(f"\n\nBENCHMARK STATISTICS - WITHOUT PROMPT_HISTORY FILES")
    print("=" * 80)
    print(
        "(Shows how many times each benchmark was successfully solved by each model WITHOUT prompt_history files)"
    )
    print()

    if not benchmark_stats_without_history:
        print("No benchmarks found that were solved without prompt_history files.")
    else:
        # Create a summary table for solutions without prompt history
        print(
            f"{'Benchmark':<30} | "
            + " | ".join(f"{model:>12}" for model in all_models)
            + " | Total"
        )
        print("-" * (32 + len(all_models) * 15 + 8))

        benchmark_totals_no_history = {}
        model_totals_no_history = {model: 0 for model in all_models}

        for benchmark in sorted(benchmark_stats_without_history.keys()):
            row = f"{benchmark:<30} | "
            benchmark_total = 0

            for model in all_models:
                count = benchmark_stats_without_history[benchmark].get(model, 0)
                row += f"{count:>12} | "
                benchmark_total += count
                model_totals_no_history[model] += count

            row += f"{benchmark_total:>5}"
            print(row)
            benchmark_totals_no_history[benchmark] = benchmark_total

        # Print totals row for solutions without prompt history
        print("-" * (32 + len(all_models) * 15 + 8))
        total_row = f"{'TOTAL':<30} | "
        grand_total_no_history = 0

        for model in all_models:
            total_row += f"{model_totals_no_history[model]:>12} | "
            grand_total_no_history += model_totals_no_history[model]

        total_row += f"{grand_total_no_history:>5}"
        print(total_row)

    # Summary statistics
    print(f"\n\nSUMMARY")
    print("=" * 80)
    print(f"Total unique benchmarks found: {len(benchmark_stats)}")
    print(f"Total models analyzed: {len(all_models)}")
    print(f"Total successful solutions across all models and rounds: {grand_total}")

    if benchmark_stats_without_history:
        print(f"Total solutions WITHOUT prompt_history files: {grand_total_no_history}")
        print(
            f"Total solutions WITH prompt_history files: {grand_total - grand_total_no_history}"
        )

    # Most successful model (all solutions)
    if model_totals:
        best_model = max(model_totals.items(), key=lambda x: x[1])
        print(
            f"Most successful model (all solutions): {best_model[0]} with {best_model[1]} total solutions"
        )

    # Most successful model (without prompt history)
    if benchmark_stats_without_history and model_totals_no_history:
        best_model_no_history = max(model_totals_no_history.items(), key=lambda x: x[1])
        print(
            f"Most successful model (without prompt_history): {best_model_no_history[0]} with {best_model_no_history[1]} solutions"
        )

    # Most solved benchmark (all solutions)
    if benchmark_totals:
        most_solved = max(benchmark_totals.items(), key=lambda x: x[1])
        print(
            f"Most solved benchmark (all solutions): {most_solved[0]} (solved {most_solved[1]} times)"
        )

        # Least solved benchmark (all solutions)
        least_solved = min(benchmark_totals.items(), key=lambda x: x[1])
        print(
            f"Least solved benchmark (all solutions): {least_solved[0]} (solved {least_solved[1]} times)"
        )

    # Most solved benchmark (without prompt history)
    if benchmark_stats_without_history and benchmark_totals_no_history:
        most_solved_no_history = max(
            benchmark_totals_no_history.items(), key=lambda x: x[1]
        )
        print(
            f"Most solved benchmark (without prompt_history): {most_solved_no_history[0]} (solved {most_solved_no_history[1]} times)"
        )


if __name__ == "__main__":
    analyze_results()
