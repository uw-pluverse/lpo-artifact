from openai import OpenAI
import time
from . import strip_code_wrapper


class OpenAIAPIModel:
    def __init__(self, base_url, key, model, system_prompt, reasoning_effort=None):
        self.base_url = base_url
        self.model = model
        self.system_prompt = system_prompt
        self.client = OpenAI(base_url=base_url, api_key=key)
        self.reasoning_effort = reasoning_effort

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
        if self.reasoning_effort:
            response = self.client.chat.completions.create(
                model=f"{self.model}",
                reasoning_effort=self.reasoning_effort,
                messages=messages,
            )
        else:
            response = self.client.chat.completions.create(
                model=f"{self.model}",
                messages=messages,
            )
        if not response.choices:
            return ""
        result = response.choices[0].message.content
        if not result:
            return ""
        result = strip_code_wrapper(result)
        return result
