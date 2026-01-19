import argparse
import os
import subprocess
import tempfile

OPT_PATH = "../third_party/llvm/bin/opt"

def main():
    parser = argparse.ArgumentParser(
        prog="LLVM IR verifier",
        description="Check how many extracted IR files are valid",
    )
    parser.add_argument(
        "folder", help="folder that contains LLVM IR files to check"
    )
    args = parser.parse_args()
    valid_count = 0
    file_total = 0
    for _, _, ir_files in os.walk(args.folder):
        for filename in ir_files:
            if not filename.endswith('ll') or filename.endswith('_global.ll'):
                continue
            global_file_name = filename.split('_x_')[0]+'_global.ll'
            file_total += 1
            ir = os.path.join(args.folder, filename)
            ir_global = os.path.join(args.folder, global_file_name)
            with open(ir_global, 'r') as f:
                ir_global_content = f.read()
            with open(ir, 'r') as f:
                ir_content = f.read()
            tmp_file = tempfile.NamedTemporaryFile()
            with open(tmp_file.name, 'w') as f:
                f.write(ir_global_content)
                f.write('\n')
                f.write(ir_content)
            proc = subprocess.run(
                f"{OPT_PATH} -passes=verify {tmp_file.name}",
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                shell=True
            )
            returncode = proc.returncode
            if returncode == 0:
                valid_count += 1
            else:
                print(proc.stderr.decode())
    print(f"# of valid IR files: {valid_count}")
    print(f"# of IR files in total: {file_total}")

if __name__ == '__main__':
    main()