import argparse
import os
import shutil


def get_line_num_in_function(file: str) -> int:
    start_count = False
    count = 0
    with open(file, "r") as f:
        for line in f.readlines():
            if line.startswith("define"):
                start_count = True
            if line.startswith("}"):
                return count
            if (
                start_count
                and line.strip()
                and not line.startswith(";")
                and not line.endswith(":")
            ):
                count += 1
    return count


def main():
    parser = argparse.ArgumentParser(
        prog="Results Checker",
        description="Check whether the LLM-output result has fewer line than the original LLVM IR.",
    )
    parser.add_argument("result_folder", help="folder that contains results")
    args = parser.parse_args()
    uninteresting_folder = os.path.join(args.result_folder, "uninteresting")
    if not os.path.exists(uninteresting_folder):
        os.mkdir(uninteresting_folder)
    for file in os.listdir(args.result_folder):
        if not file.endswith(".ll"):
            continue
        result = os.path.join(args.result_folder, file)
        orig = os.path.join(args.result_folder, file + ".orig")
        opt = os.path.join(args.result_folder, file + ".opt")
        prompt = os.path.join(args.result_folder, file + "_prompt_history.txt")
        num_lines = get_line_num_in_function(result)
        orig_num_lines = get_line_num_in_function(orig)
        if num_lines < orig_num_lines - 1 and num_lines > 3:
            print(file, num_lines, orig_num_lines)
        else:
            dest_result = os.path.join(uninteresting_folder, file)
            dest_orig = os.path.join(uninteresting_folder, file + ".orig")
            dest_opt = os.path.join(uninteresting_folder, file + ".opt")
            dest_prompt = os.path.join(
                uninteresting_folder, file + "_prompt_history.txt"
            )
            shutil.move(result, dest_result)
            shutil.move(orig, dest_orig)
            shutil.move(opt, dest_opt)
            if os.path.exists(prompt):
                shutil.move(prompt, dest_prompt)


if __name__ == "__main__":
    main()
