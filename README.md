# LPO

## Results of RQ1

The benchmarks are saved in ```previously_reported```, and the raw results of LPO are in ```rq1_results_lpo```.
Run ```python parse_rq1_results.py``` to get detailed information about the results. 
The results of Souper and Minotaur are in ```rq1_results_souper``` and ```rq1_results_minotaur``` respectively.


## Steps to launch LPO

### 1. Build up-to-date LLVM
At the project root directory, run:
```bash
mkdir third_party
cd scripts
./build-internal-clang.sh ../third_party/llvm <number of cpu>
```

### 2. Build Alive2
At the project root directory, run:
```bash
cd third_party
git clone https://github.com/AliveToolkit/alive2.git
cd alive2
mkdir build
cd build
CC="../../llvm/bin/clang" CXX="../../llvm/bin/clang++" LLVM_DIR="../../llvm/lib/cmake/llvm" cmake -GNinja -DBUILD_TV=1 -DCMAKE_BUILD_TYPE=Release ..
ninja
```

### 3. Build lpo-extractor
At the project root directory, run:

```bash
mkdir build
cd build
 CC="../third_party/llvm/bin/clang" CXX="../third_party/llvm/bin/clang++" LLVM_DIR="../third_party/llvm/lib/cmake/llvm" cmake .. -DCMAKE_BUILD_TYPE=Release -G Ninja
ninja
```

### 4. Extract instruction sequence
1. Get some optimized LLVM IR files from, for example, [llvm-opt-benchmark](https://github.com/dtcxzyw/llvm-opt-benchmark)<br>
At the project root directory, run:
    ```bash
    mkdir corpus
    cd corpus
    # get arbitrary number of optimized .ll files
    wget https://raw.githubusercontent.com/dtcxzyw/llvm-opt-benchmark/refs/heads/main/bench/<program_name>/optimized/<file_name>.ll
    ```
2. Run lpo-extractor<br>
At the project root directory, run:
    ```bash
    mkdir extracted
    ./build/lpo-extractor corpus/* -o extracted -j <number of cpu>
    ```

### 5. Launch LPO
At the project root directory, run:
```bash
mkdir results
cd scripts
# if using OpenAI compatible API
python launch_lpo.py ../extracted -o ../results --model gemini-2.5-flash-low -k <API key>

# if using ollama
# 1. setup ollama
OLLAMA_HOST="http://127.0.0.1:12321" ollama serve
# 2. deploy model
ollama run llama3.3
# Launch lpo
python launch_lpo.py ../extracted -o ../results --model llama3.3
```