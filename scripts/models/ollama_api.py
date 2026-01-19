from ollama import Client
from . import strip_code_wrapper

client = Client(host="http://localhost:12321")


class OllamaAPIModel:
    def __init__(self, model, system_prompt):
        self.model = model
        self.system_prompt = system_prompt

    def query_model(self, ir_file: str, iterative_prompt) -> str:
        with open(ir_file, "r") as f:
            file_content = f.read()
        messages = [
            {"role": "system", "content": f"{self.system_prompt}"},
            {
                "role": "user",
                "content": f"{file_content}",
            },
        ]
        messages.extend(iterative_prompt)
        response = client.chat(model=f"{self.model}", messages=messages)
        result = response["message"]["content"]
        result = strip_code_wrapper(result)
        return result
