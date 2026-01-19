import argparse
import tempfile
import os
import subprocess
import time
import shutil
from typing import Tuple, Any
import sys
import models.ollama_api
import models.openai_api
import logging
from check_fewer_line import get_line_num_in_function

ALIVE2_PATH = "../third_party/alive2/build/alive-tv"
OPT_PATH = "../third_party/llvm/bin/opt"

RETRY_LIMIT = 2

# SYSTEM_PROMPT = "Now, you are an expert in LLVM IR peephole optimization. \
# I will give you a LLVM IR function, \
# please output the optimal equivalent LLVM IR funtion for the one that I provide. \
# PLEASE ONLY OUTPUT THE OPTIMIZED IR FUNCTION. DO NOT OUTPUT ANYTHING ELSE. \
# If the result is incorrect, I will provide you with feedback like error messages. \
# Please correct the optimization based on the feedback."

SYSTEM_PROMPT = "You are an expert in LLVM IR peephole optimization. I will provide you with a LLVM IR function. \
Your task is to output the optimal equivalent or more defined LLVM IR function for the one that I provide. \
If the provided LLVM IR function cannot be further optimized, please simply respond with two words: 'already optimal'. \
Otherwise, please make sure that the output LLVM IR function is correct and better than the original one. \
only output the optimized IR function without any additional explanations or text. \
If the result has syntax error, I will provide you with the error message. \
If the result cannot be proven to be equivalent to or more defined than the original IR function by Alive2, I will provide you with the error message \
or a counterexample.\
Please correct the optimization based on the feedback (still only output the optimized IR function)."


def get_model(model_name, key=None):
    if model_name == "deepseek-v3":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://api.deepseek.com",
            key,
            "deepseek-chat",
            SYSTEM_PROMPT,
        )
    elif model_name == "gpt-4.1":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://api.openai.com/v1",
            key,
            "gpt-4o",
            SYSTEM_PROMPT,
        )
    elif model_name == "o4-mini":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://api.openai.com/v1",
            key,
            "o4-mini",
            SYSTEM_PROMPT,
        )
    elif model_name == "gemini-2.0-flash":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://generativelanguage.googleapis.com/v1beta/openai/",
            key,
            "gemini-2.0-flash",
            SYSTEM_PROMPT,
        )
    elif model_name == "gemini-2.0-flash-low":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://generativelanguage.googleapis.com/v1beta/openai/",
            key,
            "gemini-2.0-flash-thinking-exp-01-21",
            SYSTEM_PROMPT,
            reasoning_effort="low",
        )
    elif model_name == "gemini-2.0-flash-medium":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://generativelanguage.googleapis.com/v1beta/openai/",
            key,
            "gemini-2.0-flash-thinking-exp-01-21",
            SYSTEM_PROMPT,
            reasoning_effort="medium",
        )
    elif model_name == "gemini-2.5-flash-lite":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://generativelanguage.googleapis.com/v1beta/openai/",
            key,
            "gemini-2.5-flash-lite",
            SYSTEM_PROMPT,
        )
    elif model_name == "gemini-2.5-flash-low":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://generativelanguage.googleapis.com/v1beta/openai/",
            key,
            "gemini-2.5-flash-lite",
            SYSTEM_PROMPT,
            reasoning_effort="low",
        )
    elif model_name == "gemini-2.5-flash-medium":
        if not key:
            sys.exit(f"a key is needed for using {model_name}")
        return models.openai_api.OpenAIAPIModel(
            "https://generativelanguage.googleapis.com/v1beta/openai/",
            key,
            "gemini-2.5-flash-lite",
            SYSTEM_PROMPT,
            reasoning_effort="medium",
        )
    else:
        try:
            return models.ollama_api.OllamaAPIModel(model_name, SYSTEM_PROMPT)
        except Exception as e:
            log_print(f"Error initializing model {model_name}: {e}")
            exit(1)


def setup_logging(log_path=None):
    """Setup logging configuration to log_print to console and optionally to file"""
    # Create logger
    logger = logging.getLogger()
    logger.setLevel(logging.INFO)

    # Clear any existing handlers
    logger.handlers.clear()

    # Create formatter
    formatter = logging.Formatter("%(message)s")

    # Console handler
    console_handler = logging.StreamHandler(sys.stdout)
    console_handler.setLevel(logging.INFO)
    console_handler.setFormatter(formatter)
    logger.addHandler(console_handler)

    # File handler if log path is specified
    if log_path:
        file_handler = logging.FileHandler(log_path, mode="w")
        file_handler.setLevel(logging.INFO)
        file_handler.setFormatter(formatter)
        logger.addHandler(file_handler)

    return logger


def log_print(*args, **kwargs):
    """log_print function that also logs to file if logging is configured"""
    message = " ".join(str(arg) for arg in args)
    logging.info(message)


def run_opt(response_file: str, output_file: str) -> Tuple[int, str]:
    proc = subprocess.run(
        f"{OPT_PATH} -O3 -S {response_file} -o {output_file}",
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        shell=True,
    )
    exitcode = proc.returncode
    err = proc.stderr.decode()
    return exitcode, err


def query_alive2(orig_file: str, response_file: str) -> Tuple[str, str]:
    command = f"{ALIVE2_PATH} --func=src {orig_file} {response_file}"
    proc = subprocess.run(
        command,
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        shell=True,
    )
    result = proc.stdout.decode()
    err = proc.stderr.decode()
    return result, err


def get_counter_example(result: str) -> str:
    lines = result.split("\n")
    counter_example = []
    begin_recording = False
    for line in lines:
        if line.startswith("Summary:"):
            break
        if line.startswith("Transformation doesn't verify!"):
            begin_recording = True
            continue
        if begin_recording:
            if line.strip() == "":
                continue
            counter_example.append(line.strip())
    return "\n".join(counter_example)


def get_error_msg(result: str) -> str:
    lines = result.split("\n")
    msg = []
    for line in lines:
        msg.append(line.strip())
        if line.startswith("ERROR:"):
            return "\n".join(msg)
    return ""


def parse_and_record_alive2_result(result: str, summary) -> str:
    split_result = result.split()
    if len(split_result) > 13 and split_result[-13] == "Summary:":
        if split_result[-9] == "1":  # incorrect
            summary["ne"] += 1
            return "ne"
        elif split_result[-3] == "1":  # error
            summary["error"] += 1
            return "error"
        elif split_result[-6] == "1":  # failed
            summary["undecide"] += 1
            return "undecide"
        elif split_result[-12] == "1":  # eq
            if split_result[-15] == "(syntactically" and split_result[-14] == "equal)":
                summary["no_change"] += 1
                return "no_change"
            else:
                summary["eq"] += 1
                return "eq"
    return "unknown"


def preprocess_ir_pairs(
    orig_file: str, response_file: str, patch: bool
) -> Tuple[Any, Any]:
    orig_file_name = os.path.basename(orig_file)
    orig_file_dir = os.path.dirname(orig_file)
    global_info_file_name = (
        "original$" + "$".join(orig_file_name.split("$")[:-1]) + ".ll"
    )
    global_info_file = os.path.join(orig_file_dir, global_info_file_name)

    patched_orig_file = tempfile.NamedTemporaryFile(prefix="orig_")
    patched_response_file = tempfile.NamedTemporaryFile(prefix="new_")
    global_info = ""
    if patch:
        with open(global_info_file, "r") as f:
            global_info = f.read()

    with open(patched_orig_file.name, "w") as f:
        with open(orig_file, "r") as ir:
            ir_content = ir.read()
        f.write(global_info)
        f.write(ir_content)

    with open(patched_response_file.name, "w") as f:
        with open(response_file, "r") as ir:
            ir_content = ir.read()
        f.write(global_info)
        f.write(ir_content)
    return patched_orig_file, patched_response_file


def contains_more_or_equal_lines(orig_file: str, response_file: str) -> bool:
    orig_line_num = get_line_num_in_function(orig_file)
    response_line_num = get_line_num_in_function(response_file)
    if response_line_num >= orig_line_num:
        return True
    else:
        return False


def main():
    parser = argparse.ArgumentParser(
        prog="LPO launcher",
        description="LPO laucher takes as input a set of LLVM IR bitcode files. \
                        For each file, it queries a LLM to get a new bitcode file with \
                        potentially better performance. And then it checks whether the \
                        new bitcode file is equivalent with the original one with Alive2. \
                        Equivalent bitcode files will be saved for further analysis",
    )
    parser.add_argument(
        "src_folder", help="folder that contains input LLVM IR bitcode files"
    )
    parser.add_argument("-m", "--model", help="large language model to use")
    parser.add_argument(
        "-k", "--key", default=None, type=str, help="the key for calling the model API"
    )
    parser.add_argument(
        "--patch",
        action="store_true",
        default=True,
        help="patch the IR with global info",
    )
    parser.add_argument(
        "--no-patch",
        action="store_false",
        dest="patch",
        help="don't patch the IR with global info",
    )
    parser.add_argument(
        "--save-all",
        action="store_true",
        default=False,
        help="save all the generated IR files, even if they are not equivalent to the original ones",
    )
    parser.add_argument(
        "-s",
        "--start",
        default=0,
        type=int,
        help="the index from which lpo should start process.",
    )
    parser.add_argument(
        "-o", "--output", help="directory to save the equivalent bitcode files"
    )
    parser.add_argument(
        "--log-path", default=None, type=str, help="path to save the log file"
    )
    args = parser.parse_args()
    logger = setup_logging(args.log_path)
    if not os.path.isdir(args.output):
        log_print(f"The given output directory {args.output} does not exist")
        return -1
    if not os.path.isdir(args.src_folder):
        log_print(f"The given output directory {args.src_folder} does not exist")
        return -1
    count = 0
    summary = {
        "ne": 0,
        "error": 0,
        "eq": 0,
        "unknown": 0,
        "undecide": 0,
        "syntax_error": 0,
        "not_cheaper": 0,
        "no_change": 0,
        "already_optimal": 0,
        "eq_after_feedback": 0,
    }
    model = get_model(args.model, args.key)
    start = time.time()  # Record start time
    log_print(f"Starting LPO at {time.strftime('%H:%M:%S')}")
    for _, _, orig_files in os.walk(args.src_folder):
        for orig_filename in orig_files:
            if not orig_filename.endswith("ll") or orig_filename.startswith("original"):
                continue
            if count < args.start:
                count += 1
                continue
            orig_file = os.path.join(args.src_folder, orig_filename)
            count += 1
            log_print(
                f"[{time.strftime('%H:%M:%S')}] Processing {orig_file} ({count}) "
            )
            attempt_count = 0
            iterative_prompt = []
            res = "unknown"
            response = ""
            opt_output_path = ""
            while attempt_count <= RETRY_LIMIT:
                response = model.query_model(orig_file, iterative_prompt)
                # log_print(response)
                if response == "already optimal":
                    res = "already_optimal"
                    summary["already_optimal"] += 1
                    break
                iterative_prompt.append({"role": "assistant", "content": response})
                tmp_file = tempfile.NamedTemporaryFile()
                with open(tmp_file.name, "w") as f:
                    f.write(response)

                patched_orig_file, patched_response_file = preprocess_ir_pairs(
                    orig_file, tmp_file.name, args.patch
                )
                opt_output_file = tempfile.NamedTemporaryFile(prefix="opt_")
                opt_output_path = opt_output_file.name

                exitcode, err = run_opt(
                    patched_response_file.name, opt_output_file.name
                )
                if exitcode != 0:
                    attempt_count += 1
                    iterative_prompt.append(
                        {
                            "role": "user",
                            "content": "The following is the error output by running"
                            + f"```opt -O3 -S``` with the IR you provided:\n{err}\n"
                            + "Please output a correct optimized function based on the error message.",
                        }
                    )
                    summary["syntax_error"] += 1
                    log_print(f"Feedback: {iterative_prompt[-1]['content']}")
                    continue
                if contains_more_or_equal_lines(orig_file, tmp_file.name):
                    summary["not_cheaper"] += 1
                    break
                result, err = query_alive2(patched_orig_file.name, opt_output_file.name)
                if err:
                    log_print(err)
                    break
                res = parse_and_record_alive2_result(result, summary)
                if res == "undecide" and attempt_count < RETRY_LIMIT:
                    error_msg = get_error_msg(result)
                    if not error_msg:
                        log_print("No error message found in the Alive2 result.")
                        break
                    attempt_count += 1
                    iterative_prompt.append(
                        {
                            "role": "user",
                            "content": "Alive2 failed to verify the equivalence of the IR you provided. "
                            + f"The error message is: {error_msg}\n"
                            + "Please output a correct optimized function based on the error message.",
                        }
                    )
                    log_print(f"Feedback: {iterative_prompt[-1]['content']}")
                    continue
                elif res == "ne" and attempt_count < RETRY_LIMIT:
                    counter_example = get_counter_example(result)
                    if not counter_example:
                        log_print("No counterexample found in the Alive2 result.")
                        break
                    attempt_count += 1
                    if not counter_example:
                        break
                    iterative_prompt.append(
                        {
                            "role": "user",
                            "content": "The IR you provide is not equivalent to the original one."
                            + " Below is a counterexample output by Alive2:\n"
                            + f"```{counter_example}```\n"
                            + "Please output a correct optimized function based on the error message.",
                        }
                    )
                    log_print(f"Feedback: {iterative_prompt[-1]['content']}")
                    continue
                break
            if res == "eq" or args.save_all and res != "already_optimal":
                if attempt_count > 0:
                    if res == "eq":
                        summary["eq_after_feedback"] += 1
                    prompt_history_file = os.path.join(
                        args.output, f"{orig_filename}_prompt_history.txt"
                    )
                    for prompt in iterative_prompt:
                        with open(prompt_history_file, "a") as f:
                            f.write(f"{prompt['role']}: {prompt['content']}\n")
                orig_file_copy = os.path.join(args.output, f"{orig_filename}.orig")
                if args.save_all:
                    output_file = os.path.join(args.output, f"{orig_filename}_{res}")
                else:
                    output_file = os.path.join(args.output, orig_filename)
                opt_output_file_copy = os.path.join(args.output, f"{orig_filename}.opt")
                shutil.copy(orig_file, orig_file_copy)
                shutil.copy(opt_output_path, opt_output_file_copy)
                with open(output_file, "w") as f:
                    f.write(response)

            log_print("Summary:")
            for key, value in summary.items():
                log_print(f"  {key}: {value}")
            log_print(f"Current Time: {time.strftime('%H:%M:%S')}")
        break
    end = time.time()  # Record end time
    log_print(f"Execution time: {end - start:.6f} seconds")


if __name__ == "__main__":
    main()
