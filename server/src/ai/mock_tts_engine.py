from __future__ import annotations

import math
import re
import wave
from pathlib import Path

from src.api.tts_contract import (
    parse_tts_model_validation_request,
    parse_tts_segment_request,
    validate_synthesis_options,
)
from src.ai.tts_engine import SegmentAudioResult


class MockTtsEngine:
    def __init__(self, cache_dir: Path) -> None:
        self.cache_dir = cache_dir
        self.cache_dir.mkdir(parents=True, exist_ok=True)

    def synthesize_segment(self, request: dict) -> SegmentAudioResult:
        tts_request = parse_tts_segment_request(request)
        segment = tts_request.segment

        duration_ms = self._estimate_duration_ms(segment.text)
        audio_path = self.cache_dir / f"{self._sanitize(segment.session_id)}_{self._sanitize(segment.segment_id)}.wav"
        self._write_tone_wave(audio_path, duration_ms, segment.segment_id)

        return SegmentAudioResult(
            session_id=segment.session_id,
            segment_id=segment.segment_id,
            audio_path=audio_path.resolve(),
            duration_ms=duration_ms,
        )

    def validate_model(self, request: dict) -> None:
        validation_request = parse_tts_model_validation_request(request)
        issues = validate_synthesis_options(validation_request.synthesis)
        if issues:
            raise ValueError("; ".join(issue.message for issue in issues))

    @staticmethod
    def _estimate_duration_ms(text: str) -> int:
        visible_count = len([character for character in text if not character.isspace()])
        return max(800, min(4200, 450 + visible_count * 95))

    @staticmethod
    def _sanitize(value: str) -> str:
        sanitized = re.sub(r"[^A-Za-z0-9_.-]+", "_", value)
        return sanitized.strip("._") or "segment"

    @staticmethod
    def _write_tone_wave(path: Path, duration_ms: int, segment_id: str) -> None:
        path.parent.mkdir(parents=True, exist_ok=True)
        sample_rate = 24_000
        amplitude = 8000
        sample_count = int(sample_rate * duration_ms / 1000)
        frequency = 360 + (sum(ord(character) for character in segment_id) % 220)

        with wave.open(str(path), "wb") as wave_file:
            wave_file.setnchannels(1)
            wave_file.setsampwidth(2)
            wave_file.setframerate(sample_rate)

            frames = bytearray()
            fade_sample_count = min(sample_rate // 80, sample_count // 2)
            for sample_index in range(sample_count):
                envelope = 1.0
                if fade_sample_count > 0 and sample_index < fade_sample_count:
                    envelope = sample_index / fade_sample_count
                elif fade_sample_count > 0 and sample_index > sample_count - fade_sample_count:
                    envelope = (sample_count - sample_index) / fade_sample_count

                sample = int(amplitude * envelope * math.sin(2.0 * math.pi * frequency * sample_index / sample_rate))
                frames.extend(sample.to_bytes(2, byteorder="little", signed=True))

            wave_file.writeframes(bytes(frames))
