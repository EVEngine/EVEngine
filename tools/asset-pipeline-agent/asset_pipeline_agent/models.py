"""OpenAI 兼容 / opencode-go 模型客户端（需求解析 + 候选选择），仅标准库。"""

from __future__ import annotations

import json
import urllib.request
import urllib.error
from typing import Any, Dict, List, Optional


class ModelError(RuntimeError):
    pass


class OpenAIClient:
    """极简 OpenAI 兼容 /chat/completions 客户端（零依赖）。

    base_url 可指向任意 OpenAI 兼容网关（OpenAI、Ollama、vLLM、opencode-go 等）。
    """

    def __init__(self, spec: Dict[str, Any]):
        self.base_url = (spec.get("base_url") or "").rstrip("/")
        self.model = spec.get("model") or ""
        self.api_key = spec.get("api_key") or ""
        self.vision = bool(spec.get("vision", False))
        self.temperature = float(spec.get("temperature", 0.2))
        self.max_tokens = int(spec.get("max_tokens", 1024))
        self.timeout = float(spec.get("timeout", 60))

    def complete(self, messages: List[Dict[str, Any]]) -> str:
        payload_messages = [dict(m) for m in messages]
        body: Dict[str, Any] = {
            "model": self.model,
            "messages": payload_messages,
            "temperature": self.temperature,
            "max_tokens": self.max_tokens,
        }
        req = urllib.request.Request(
            f"{self.base_url}/chat/completions",
            data=json.dumps(body).encode("utf-8"),
            headers={
                "Content-Type": "application/json",
                "Authorization": f"Bearer {self.api_key}" if self.api_key else "",
            },
            method="POST",
        )
        try:
            with urllib.request.urlopen(req, timeout=self.timeout) as resp:
                data = json.loads(resp.read().decode("utf-8"))
        except urllib.error.HTTPError as e:
            detail = e.read().decode("utf-8", "replace")[:500]
            raise ModelError(f"{self.model}: HTTP {e.code} {detail}") from e
        except urllib.error.URLError as e:
            raise ModelError(f"{self.model}: {e.reason}") from e

        try:
            return data["choices"][0]["message"]["content"] or ""
        except (KeyError, IndexError) as e:
            raise ModelError(f"{self.model}: unexpected response {str(data)[:300]}") from e


def parse_json_block(text: str) -> Optional[Any]:
    """Parse complete JSON or the first valid object/array embedded in prose."""
    if not text:
        return None
    try:
        return json.loads(text)
    except json.JSONDecodeError:
        pass
    decoder = json.JSONDecoder()
    for start, char in enumerate(text):
        if char not in "{[":
            continue
        try:
            value, _ = decoder.raw_decode(text, start)
            return value
        except json.JSONDecodeError:
            continue
    return None
