# LPO

Artifact for the paper ["LPO: Discovering Missed Peephole Optimizations with Large Language Models"](https://dl.acm.org/doi/10.1145/3779212.3790184) (ASPLOS 2026).

LPO takes a set of LLVM IR functions, queries an LLM to propose an better-optimized version of each function, and uses [Alive2](https://github.com/AliveToolkit/alive2) to verify that the proposed rewrite is semantically equivalent to (or more defined than) the original. Verified rewrites that are strictly better than LLVM `-O3` expose missed peephole optimization opportunities in LLVM.

## Citation

```bibtex
@inproceedings{xu2026lpo,
  title={LPO: Discovering Missed Peephole Optimizations with Large Language Models},
  author={Xu, Zhenyang and Xu, Hongxu and Tian, Yongqiang and Zhou, Xintong and Sun, Chengnian},
  booktitle={Proceedings of the 31st ACM International Conference on Architectural Support for Programming Languages and Operating Systems, Volume 2},
  pages={1136--1150},
  year={2026}
}
```

## Contents

- [LPO](#lpo)
  - [Citation](#citation)
  - [Contents](#contents)
  - [RQ1 Results](#rq1-results)
  - [Running LPO](#running-lpo)
    - [1. Build up-to-date LLVM](#1-build-up-to-date-llvm)
    - [2. Build Alive2](#2-build-alive2)
    - [3. Build lpo-extractor](#3-build-lpo-extractor)
    - [4. Extract instruction sequences](#4-extract-instruction-sequences)
    - [5. Launch LPO](#5-launch-lpo)

## RQ1 Results

| Directory | Contents |
|---|---|
| `previously_reported` | Benchmarks of previously reported missed peephole optimizations. |
| `rq1_results_lpo` | Raw LPO outputs on the benchmark. |
| `rq1_results_souper` | Raw [Souper](https://github.com/google/souper) results on the same benchmark. |
| `rq1_results_minotaur` | Raw [Minotaur](https://github.com/minotaur-toolkit/minotaur) results on the same benchmark. |

To reproduce the summary numbers reported in the paper, run:

```bash
python parse_rq1_results.py
```

## Running LPO

All commands below assume the project root as the current directory unless stated otherwise.

### 1. Build up-to-date LLVM

```bash
mkdir third_party
cd scripts
./build-internal-clang.sh ../third_party/llvm <number_of_cpus>
```

### 2. Build Alive2

```bash
cd third_party
git clone https://github.com/AliveToolkit/alive2.git
cd alive2
mkdir build && cd build
CC="../../llvm/bin/clang" \
CXX="../../llvm/bin/clang++" \
LLVM_DIR="../../llvm/lib/cmake/llvm" \
cmake -GNinja -DBUILD_TV=1 -DCMAKE_BUILD_TYPE=Release ..
ninja
```

### 3. Build lpo-extractor

```bash
mkdir build && cd build
CC="../third_party/llvm/bin/clang" \
CXX="../third_party/llvm/bin/clang++" \
LLVM_DIR="../third_party/llvm/lib/cmake/llvm" \
cmake -GNinja -DCMAKE_BUILD_TYPE=Release ..
ninja
```

### 4. Extract instruction sequences

1. Collect some optimized LLVM IR files, e.g. from [llvm-opt-benchmark](https://github.com/dtcxzyw/llvm-opt-benchmark):

    ```bash
    mkdir corpus && cd corpus
    # fetch any number of optimized .ll files
    wget https://raw.githubusercontent.com/dtcxzyw/llvm-opt-benchmark/refs/heads/main/bench/<program_name>/optimized/<file_name>.ll
    ```

2. Run `lpo-extractor` to split each module into single-function IR files:

    ```bash
    mkdir extracted
    ./build/lpo-extractor corpus/* -o extracted -j <number_of_cpus>
    ```

### 5. Launch LPO

```bash
mkdir results
cd scripts
```

**Option A — OpenAI-compatible API** (OpenAI, DeepSeek, Gemini, ...):

```bash
python launch_lpo.py ../extracted -o ../results \
    --model gemini-2.5-flash-low -k <API_KEY>
```

Supported `--model` values: `gpt-4.1`, `o4-mini`, `deepseek-v3`, `gemini-2.0-flash`, `gemini-2.0-flash-low`, `gemini-2.0-flash-medium`, `gemini-2.5-flash-lite`, `gemini-2.5-flash-low`, `gemini-2.5-flash-medium`, plus any local model served via Ollama.

**Option B — Local model via [Ollama](https://ollama.com/)**:

```bash
# 1. start the Ollama server
OLLAMA_HOST="http://127.0.0.1:12321" ollama serve

# 2. pull / run the model
ollama run llama3.3

# 3. launch LPO (no API key needed)
python launch_lpo.py ../extracted -o ../results --model llama3.3
```

Useful flags: `--no-patch` (skip patching IR with global info), `--save-all` (keep non-equivalent outputs for inspection), `-s/--start` (resume from a given index), `--log-path` (write a log file). See `python launch_lpo.py -h` for the full list.
