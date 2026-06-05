from __future__ import annotations

import json
import queue
import re
import subprocess
import sys
import threading
import time
import wave
from pathlib import Path
from typing import Any, Callable

from src.api.tts_contract import (
    TtsSegmentRequest,
    TtsSynthesisOptions,
    parse_tts_model_validation_request,
    parse_tts_segment_request,
    validate_synthesis_options,
)
from src.ai.tts_engine import SegmentAudioResult, TtsRequestCancelled


class GptSovitsAdapter:
    """Subprocess bridge for the real GPT-SoVITS runtime.

    The concrete GPT-SoVITS environment can live outside this server package.
    This adapter writes a stable request JSON file, invokes a bridge script, and
    expects that bridge script to create the requested wav file.
    """

    def __init__(
        self,
        cache_dir: Path,
        bridge_script_path: Path,
        python_executable: str = sys.executable,
        timeout_seconds: int = 180,
        http_url: str = "",
        is_queue_token_cancelled: Callable[[str, str], bool] | None = None,
    ) -> None:
        self.cache_dir = cache_dir
        self.bridge_script_path = bridge_script_path
        self.python_executable = python_executable
        self.timeout_seconds = timeout_seconds
        self.http_url = http_url
        self.is_queue_token_cancelled = is_queue_token_cancelled
        self.current_ckpt_model_path = ""
        self.current_pth_model_path = ""
        self._synthesis_lock = threading.RLock()
        self._ensure_cache_directories()

    def _ensure_cache_directories(self) -> None:
        self.cache_dir.mkdir(parents=True, exist_ok=True)
        (self.cache_dir / "requests").mkdir(parents=True, exist_ok=True)

    def synthesize_segment(self, request: dict) -> SegmentAudioResult:
        tts_request = parse_tts_segment_request(request)
        request_id = tts_request.request_id or f"{tts_request.segment.session_id}:{tts_request.segment.segment_id}"
        queued_at = time.monotonic()
        print(
            "[debug][gpt-sovits] queued "
            f"request={request_id} segment={tts_request.segment.segment_id} "
            f"character={tts_request.synthesis.character_id} language={tts_request.synthesis.language_code} "
            f"tone={tts_request.synthesis.tone_id} text_length={len(tts_request.segment.text)}",
            flush=True,
        )
        self._raise_if_cancelled(tts_request, "before_lock")
        with self._synthesis_lock:
            lock_wait_ms = int((time.monotonic() - queued_at) * 1000)
            print(
                "[debug][gpt-sovits] lock_acquired "
                f"request={request_id} segment={tts_request.segment.segment_id} wait_ms={lock_wait_ms}",
                flush=True,
            )
            self._raise_if_cancelled(tts_request, "after_lock")
            return self._synthesize_segment_locked(tts_request)

    def validate_model(self, request: dict) -> None:
        validation_request = parse_tts_model_validation_request(request)
        self._validate_synthesis_options(validation_request.synthesis)

    def _synthesize_segment_locked(self, tts_request: TtsSegmentRequest) -> SegmentAudioResult:
        started_at = time.monotonic()
        self._validate_request(tts_request)

        safe_session_id = self._sanitize(tts_request.segment.session_id)
        safe_segment_id = self._sanitize(tts_request.segment.segment_id)
        self._ensure_cache_directories()
        output_path = (self.cache_dir / f"{safe_session_id}_{safe_segment_id}.wav").resolve()
        request_path = (self.cache_dir / "requests" / f"{safe_session_id}_{safe_segment_id}.json").resolve()

        request_path.write_text(
            json.dumps(self._build_bridge_payload(tts_request, output_path), ensure_ascii=False, indent=2),
            encoding="utf-8",
        )

        command = [
            self.python_executable,
            str(self.bridge_script_path),
            "--request-json",
            str(request_path),
            "--output-wav",
            str(output_path),
        ]
        if self.http_url:
            bShouldSwitchWeights = (
                tts_request.synthesis.ckpt_model_path != self.current_ckpt_model_path
                or tts_request.synthesis.pth_model_path != self.current_pth_model_path
            )
            self._raise_if_cancelled(tts_request, "before_bridge")
            print(
                "[debug][gpt-sovits] bridge_start "
                f"request={tts_request.request_id} segment={tts_request.segment.segment_id} "
                f"switch_weights={bShouldSwitchWeights} http_url={self.http_url}",
                flush=True,
            )
            command.extend(
                [
                    "--http-url",
                    self.http_url,
                    "--http-timeout",
                    str(self.timeout_seconds),
                ]
            )
            if not bShouldSwitchWeights:
                command.append("--skip-weight-switch")
        else:
            print(
                "[debug][gpt-sovits] bridge_start "
                f"request={tts_request.request_id} segment={tts_request.segment.segment_id} http_url=none",
                flush=True,
            )

        self._run_bridge_command(command, self.timeout_seconds)

        if not output_path.exists():
            raise RuntimeError(f"GPT-SoVITS bridge did not create output wav: {output_path}")

        if self.http_url:
            self.current_ckpt_model_path = tts_request.synthesis.ckpt_model_path
            self.current_pth_model_path = tts_request.synthesis.pth_model_path

        duration_ms = self._read_wav_duration_ms(output_path)
        elapsed_ms = int((time.monotonic() - started_at) * 1000)
        print(
            "[debug][gpt-sovits] bridge_done "
            f"request={tts_request.request_id} segment={tts_request.segment.segment_id} "
            f"elapsed_ms={elapsed_ms} audio_duration_ms={duration_ms} output={output_path}",
            flush=True,
        )
        return SegmentAudioResult(
            session_id=tts_request.segment.session_id,
            segment_id=tts_request.segment.segment_id,
            audio_path=output_path,
            duration_ms=duration_ms,
        )

    def _run_bridge_command(self, command: list[str], timeout_seconds: int) -> subprocess.CompletedProcess[str]:
        process = subprocess.Popen(
            command,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            encoding="utf-8",
            errors="replace",
            bufsize=1,
        )
        output_queue: queue.Queue[str] = queue.Queue()
        output_lines: list[str] = []

        def read_output() -> None:
            assert process.stdout is not None
            for line in process.stdout:
                output_queue.put(line.rstrip())

        reader = threading.Thread(target=read_output, daemon=True)
        reader.start()

        deadline = time.monotonic() + timeout_seconds

        def drain_output() -> None:
            while True:
                try:
                    line = output_queue.get_nowait()
                except queue.Empty:
                    break
                if not line:
                    continue
                output_lines.append(line)
                print(f"[debug][gpt-sovits-bridge] {line}", flush=True)

        while process.poll() is None:
            drain_output()
            if time.monotonic() >= deadline:
                process.kill()
                reader.join(timeout=1.0)
                drain_output()
                tail = self._format_output_tail(output_lines)
                raise RuntimeError(
                    f"GPT-SoVITS bridge timed out after {timeout_seconds} seconds."
                    + (f" Last output: {tail}" if tail else "")
                )
            time.sleep(0.1)

        reader.join(timeout=1.0)
        drain_output()

        completed = subprocess.CompletedProcess(command, process.returncode, "\n".join(output_lines), "")
        if completed.returncode != 0:
            message = self._format_output_tail(output_lines) or "GPT-SoVITS bridge failed."
            raise RuntimeError(message)

        return completed

    @staticmethod
    def _format_output_tail(output_lines: list[str], max_lines: int = 8) -> str:
        return " | ".join(line.strip() for line in output_lines[-max_lines:] if line.strip())

    def _validate_request(self, request: TtsSegmentRequest) -> None:
        self._validate_synthesis_options(request.synthesis)

    def _validate_synthesis_options(self, synthesis: TtsSynthesisOptions) -> None:
        if not self.bridge_script_path.exists():
            raise ValueError(f"GPT-SoVITS bridge script does not exist: {self.bridge_script_path}")

        issues = validate_synthesis_options(synthesis)
        if issues:
            raise ValueError("; ".join(issue.message for issue in issues))

    @staticmethod
    def _build_bridge_payload(request: TtsSegmentRequest, output_path: Path) -> dict[str, Any]:
        return {
            "contract_version": request.contract_version,
            "request_id": request.request_id,
            "queue_token": request.queue_token,
            "output_wav_path": str(output_path),
            "segment": {
                "session_id": request.segment.session_id,
                "segment_id": request.segment.segment_id,
                "index": request.segment.index,
                "text": request.segment.text,
            },
            "synthesis": {
                "character_id": request.synthesis.character_id,
                "character_display_name": request.synthesis.character_display_name,
                "language_code": request.synthesis.language_code,
                "tone_id": request.synthesis.tone_id,
                "tone_display_name": request.synthesis.tone_display_name,
                "pth_model_path": request.synthesis.pth_model_path,
                "ckpt_model_path": request.synthesis.ckpt_model_path,
                "reference_audio_path": request.synthesis.reference_audio_path,
                "reference_text": request.synthesis.reference_text,
                "split_mode": request.synthesis.split_mode,
                "synthesis_rate": request.synthesis.synthesis_rate,
                "temperature": request.synthesis.temperature,
            },
        }

    @staticmethod
    def _read_wav_duration_ms(path: Path) -> int:
        with wave.open(str(path), "rb") as wav_file:
            frame_count = wav_file.getnframes()
            frame_rate = wav_file.getframerate()
            if frame_rate <= 0:
                return 0

            return int((frame_count * 1000) / frame_rate)

    @staticmethod
    def _sanitize(value: str) -> str:
        sanitized = re.sub(r"[^A-Za-z0-9_.-]+", "_", value)
        return sanitized.strip("._") or "segment"

    def _raise_if_cancelled(self, request: TtsSegmentRequest, phase: str) -> None:
        if self.is_queue_token_cancelled is None or not request.queue_token:
            return

        if not self.is_queue_token_cancelled(request.segment.session_id, request.queue_token):
            return

        print(
            "[debug][gpt-sovits] cancelled "
            f"request={request.request_id} segment={request.segment.segment_id} "
            f"token={request.queue_token} phase={phase}",
            flush=True,
        )
        raise TtsRequestCancelled("TTS request canceled by newer playback jump.")
