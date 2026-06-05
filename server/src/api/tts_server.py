from __future__ import annotations

import argparse
import json
import threading
import time
from collections import OrderedDict
from urllib import error as url_error
from urllib import request as url_request
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from typing import Any

from src.ai.gpt_sovits_adapter import GptSovitsAdapter
from src.ai.mock_tts_engine import MockTtsEngine
from src.ai.tts_engine import TtsEngine, TtsRequestCancelled

UPSTREAM_HEALTH_TIMEOUT_SECONDS = 8.0


class CancellationRegistry:
    DEFAULT_MAX_ENTRIES = 4096

    def __init__(self, max_entries: int = DEFAULT_MAX_ENTRIES) -> None:
        if max_entries <= 0:
            raise ValueError("Cancellation registry max_entries must be positive.")

        self._lock = threading.RLock()
        self._max_entries = max_entries
        self._cancelled_queue_tokens: OrderedDict[tuple[str, str], None] = OrderedDict()

    def cancel_queue_token(self, session_id: str, queue_token: str) -> None:
        if not session_id or not queue_token:
            return

        with self._lock:
            key = (session_id, queue_token)
            self._cancelled_queue_tokens[key] = None
            self._cancelled_queue_tokens.move_to_end(key)

            while len(self._cancelled_queue_tokens) > self._max_entries:
                self._cancelled_queue_tokens.popitem(last=False)

    def is_queue_token_cancelled(self, session_id: str, queue_token: str) -> bool:
        if not session_id or not queue_token:
            return False

        with self._lock:
            return (session_id, queue_token) in self._cancelled_queue_tokens


class MaidWhisperTtsRequestHandler(BaseHTTPRequestHandler):
    server_version = "MaidWhisperTts/0.1"

    def do_GET(self) -> None:
        if self.path == "/health":
            upstream_status = self.server.check_upstream_health()
            if not upstream_status["available"]:
                self._send_json(
                    HTTPStatus.SERVICE_UNAVAILABLE,
                    {
                        "status": "unavailable",
                        "message": upstream_status["message"],
                        "engineMode": self.server.engine_mode,
                        "gptSovitsUrl": self.server.gpt_sovits_url,
                    },
                )
                return

            self._send_json(
                HTTPStatus.OK,
                {
                    "status": "ok",
                    "message": f"MaidWhisper server ready ({self.server.engine_mode})",
                    "engineMode": self.server.engine_mode,
                },
            )
            return

        self._send_json(
            HTTPStatus.NOT_FOUND,
            {
                "success": False,
                "message": f"Unknown endpoint: {self.path}",
            },
        )

    def do_POST(self) -> None:
        if self.path == "/v1/models/validate":
            try:
                self._handle_model_validation_request()
            except ValueError as error:
                print(f"[debug][tts-server] model_validate_bad_request error={error}", flush=True)
                self._send_json(
                    HTTPStatus.BAD_REQUEST,
                    {
                        "success": False,
                        "message": str(error),
                    },
                )
            except Exception as error:
                print(f"[debug][tts-server] model_validate_failed error={error}", flush=True)
                self._send_json(
                    HTTPStatus.INTERNAL_SERVER_ERROR,
                    {
                        "success": False,
                        "message": f"Model validation failed: {error}",
                    },
                )
            return

        if self.path == "/v1/tts/cancel":
            try:
                self._handle_cancel_request()
            except ValueError as error:
                print(f"[debug][tts-server] cancel_bad_request error={error}", flush=True)
                self._send_json(
                    HTTPStatus.BAD_REQUEST,
                    {
                        "success": False,
                        "message": str(error),
                    },
                )
            except Exception as error:
                print(f"[debug][tts-server] cancel_failed error={error}", flush=True)
                self._send_json(
                    HTTPStatus.INTERNAL_SERVER_ERROR,
                    {
                        "success": False,
                        "message": f"TTS cancel failed: {error}",
                    },
                )
            return

        if self.path != "/v1/tts/segments":
            self._send_json(
                HTTPStatus.NOT_FOUND,
                {
                    "success": False,
                    "message": f"Unknown endpoint: {self.path}",
                },
            )
            return

        try:
            request_body = self._read_json_body()
            request_id = request_body.get("requestId", "")
            session_id = str(request_body.get("sessionId", "")).strip()
            queue_token = str(request_body.get("queueToken", "")).strip()
            segment = request_body.get("segment", {})
            segment_id = segment.get("segmentId", "")
            if self.server.is_queue_token_cancelled(session_id, queue_token):
                raise TtsRequestCancelled("TTS request canceled before synthesis.")

            started_at = time.monotonic()
            print(
                "[debug][tts-server] synth_start "
                f"request={request_id} session={segment.get('sessionId', '')} "
                f"segment={segment_id} index={segment.get('index', -1)}",
                flush=True,
            )
            audio = self.server.tts_engine.synthesize_segment(request_body)
            elapsed_ms = int((time.monotonic() - started_at) * 1000)
            print(
                "[debug][tts-server] synth_done "
                f"request={request_id} segment={segment_id} elapsed_ms={elapsed_ms} "
                f"audio={audio.audio_path} duration_ms={audio.duration_ms}",
                flush=True,
            )
            self._send_json(
                HTTPStatus.OK,
                {
                    "success": True,
                    "sessionId": audio.session_id,
                    "segmentId": audio.segment_id,
                    "audioPath": str(audio.audio_path),
                    "durationMs": audio.duration_ms,
                },
            )
        except ValueError as error:
            print(f"[debug][tts-server] synth_bad_request error={error}", flush=True)
            self._send_json(
                HTTPStatus.BAD_REQUEST,
                {
                    "success": False,
                    "message": str(error),
                },
            )
        except TtsRequestCancelled as error:
            print(f"[debug][tts-server] synth_cancelled message={error}", flush=True)
            self._send_json(
                HTTPStatus.CONFLICT,
                {
                    "success": False,
                    "message": str(error),
                },
            )
        except Exception as error:
            print(f"[debug][tts-server] synth_failed error={error}", flush=True)
            self._send_json(
                HTTPStatus.INTERNAL_SERVER_ERROR,
                {
                    "success": False,
                    "message": f"TTS synthesis failed: {error}",
                },
            )

    def log_message(self, format: str, *args: Any) -> None:
        print(f"[tts-server] {self.address_string()} - {format % args}")

    def _read_json_body(self) -> dict:
        content_length = int(self.headers.get("Content-Length", "0"))
        if content_length <= 0:
            raise ValueError("Request body is empty.")

        raw_body = self.rfile.read(content_length)
        try:
            payload = json.loads(raw_body.decode("utf-8"))
        except json.JSONDecodeError as error:
            raise ValueError(f"Invalid JSON body: {error}") from error

        if not isinstance(payload, dict):
            raise ValueError("Request body must be a JSON object.")

        return payload

    def _send_json(self, status: HTTPStatus, payload: dict) -> None:
        response_body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
        try:
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(response_body)))
            self.end_headers()
            self.wfile.write(response_body)
        except (BrokenPipeError, ConnectionAbortedError, ConnectionResetError, OSError) as error:
            print(f"[debug][tts-server] response_write_aborted error={error}", flush=True)

    def _handle_cancel_request(self) -> None:
        request_body = self._read_json_body()
        session_id = str(request_body.get("sessionId", "")).strip()
        queue_token = str(request_body.get("queueToken", "")).strip()

        if not session_id:
            raise ValueError("Missing sessionId.")

        if not queue_token:
            raise ValueError("Missing queueToken.")

        self.server.cancel_queue_token(session_id, queue_token)
        print(
            "[debug][tts-server] cancel_queue_token "
            f"session={session_id} token={queue_token}",
            flush=True,
        )
        self._send_json(
            HTTPStatus.OK,
            {
                "success": True,
                "sessionId": session_id,
                "queueToken": queue_token,
            },
        )

    def _handle_model_validation_request(self) -> None:
        request_body = self._read_json_body()
        request_id = str(request_body.get("requestId", "")).strip()
        self.server.tts_engine.validate_model(request_body)
        print(
            "[debug][tts-server] model_validate_ok "
            f"request={request_id} engine={self.server.engine_mode}",
            flush=True,
        )
        self._send_json(
            HTTPStatus.OK,
            {
                "success": True,
                "message": "Model assets are valid.",
                "engineMode": self.server.engine_mode,
            },
        )


class MaidWhisperTtsServer(ThreadingHTTPServer):
    def __init__(
        self,
        server_address: tuple[str, int],
        tts_engine: TtsEngine,
        engine_mode: str,
        gpt_sovits_url: str,
        cancellation_registry: CancellationRegistry,
    ) -> None:
        super().__init__(server_address, MaidWhisperTtsRequestHandler)
        self.tts_engine = tts_engine
        self.engine_mode = engine_mode
        self.gpt_sovits_url = gpt_sovits_url.rstrip("/")
        self.cancellation_registry = cancellation_registry

    def cancel_queue_token(self, session_id: str, queue_token: str) -> None:
        self.cancellation_registry.cancel_queue_token(session_id, queue_token)

    def is_queue_token_cancelled(self, session_id: str, queue_token: str) -> bool:
        return self.cancellation_registry.is_queue_token_cancelled(session_id, queue_token)

    def check_upstream_health(self) -> dict[str, Any]:
        if self.engine_mode != "gpt-sovits" or not self.gpt_sovits_url:
            return {
                "available": True,
                "message": "ok",
            }

        health_url = f"{self.gpt_sovits_url}/openapi.json"
        try:
            with url_request.urlopen(health_url, timeout=UPSTREAM_HEALTH_TIMEOUT_SECONDS) as response:
                status_code = response.getcode()
        except (url_error.URLError, TimeoutError, OSError) as error:
            return {
                "available": False,
                "message": f"GPT-SoVITS unavailable: {error}",
            }

        if status_code < 200 or status_code >= 300:
            return {
                "available": False,
                "message": f"GPT-SoVITS unavailable: HTTP {status_code}",
            }

        return {
            "available": True,
            "message": "ok",
        }


def build_argument_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(description="Run the MaidWhisper TTS server.")
    parser.add_argument("--host", default="127.0.0.1", help="Bind host.")
    parser.add_argument("--port", default=8000, type=int, help="Bind port.")
    parser.add_argument(
        "--engine",
        choices=("mock", "gpt-sovits"),
        default="mock",
        help="TTS engine mode.",
    )
    parser.add_argument(
        "--cache-dir",
        default=str(_default_cache_dir()),
        help="Directory for generated wav files.",
    )
    parser.add_argument(
        "--gpt-sovits-script",
        default="",
        help="Bridge script used by --engine gpt-sovits.",
    )
    parser.add_argument(
        "--gpt-sovits-python",
        default="",
        help="Python executable used to run the GPT-SoVITS bridge script.",
    )
    parser.add_argument(
        "--gpt-sovits-timeout",
        default=180,
        type=int,
        help="GPT-SoVITS bridge timeout in seconds.",
    )
    parser.add_argument(
        "--gpt-sovits-url",
        default="",
        help="Optional running GPT-SoVITS API base URL, for example http://127.0.0.1:9880.",
    )
    return parser


def run_server(
    host: str,
    port: int,
    cache_dir: Path,
    engine_mode: str,
    gpt_sovits_script: str,
    gpt_sovits_python: str,
    gpt_sovits_timeout: int,
    gpt_sovits_url: str,
) -> None:
    cancellation_registry = CancellationRegistry()
    engine = build_tts_engine(
        engine_mode=engine_mode,
        cache_dir=cache_dir,
        gpt_sovits_script=gpt_sovits_script,
        gpt_sovits_python=gpt_sovits_python,
        gpt_sovits_timeout=gpt_sovits_timeout,
        gpt_sovits_url=gpt_sovits_url,
        cancellation_registry=cancellation_registry,
    )
    server = MaidWhisperTtsServer((host, port), engine, engine_mode, gpt_sovits_url, cancellation_registry)
    print(f"MaidWhisper TTS server listening on http://{host}:{port}")
    print(f"Engine mode: {engine_mode}")
    print(f"Generated audio cache: {cache_dir.resolve()}")
    print(
        "Endpoints: GET /health, POST /v1/models/validate, "
        "POST /v1/tts/segments, POST /v1/tts/cancel"
    )
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        print("\nShutting down mock server.")
    finally:
        server.server_close()


def main() -> None:
    parser = build_argument_parser()
    args = parser.parse_args()
    run_server(
        args.host,
        args.port,
        Path(args.cache_dir),
        args.engine,
        args.gpt_sovits_script,
        args.gpt_sovits_python,
        args.gpt_sovits_timeout,
        args.gpt_sovits_url,
    )


def build_tts_engine(
    engine_mode: str,
    cache_dir: Path,
    gpt_sovits_script: str,
    gpt_sovits_python: str,
    gpt_sovits_timeout: int,
    gpt_sovits_url: str,
    cancellation_registry: CancellationRegistry,
) -> TtsEngine:
    if engine_mode == "mock":
        return MockTtsEngine(cache_dir)

    if engine_mode == "gpt-sovits":
        if not gpt_sovits_script:
            raise ValueError("--gpt-sovits-script is required when --engine gpt-sovits.")

        return GptSovitsAdapter(
            cache_dir=cache_dir,
            bridge_script_path=Path(gpt_sovits_script),
            python_executable=gpt_sovits_python or "python",
            timeout_seconds=gpt_sovits_timeout,
            http_url=gpt_sovits_url,
            is_queue_token_cancelled=cancellation_registry.is_queue_token_cancelled,
        )

    raise ValueError(f"Unsupported engine mode: {engine_mode}")


def _default_cache_dir() -> Path:
    server_root = Path(__file__).resolve().parents[2]
    return server_root / "mock-cache"


if __name__ == "__main__":
    main()
