from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
from typing import Protocol


@dataclass(frozen=True)
class SegmentAudioResult:
    session_id: str
    segment_id: str
    audio_path: Path
    duration_ms: int


class TtsRequestCancelled(RuntimeError):
    pass


class TtsEngine(Protocol):
    def synthesize_segment(self, request: dict) -> SegmentAudioResult:
        ...

    def validate_model(self, request: dict) -> None:
        ...
