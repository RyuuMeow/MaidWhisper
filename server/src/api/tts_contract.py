from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
from typing import Any


@dataclass(frozen=True)
class TtsSegment:
    session_id: str
    segment_id: str
    index: int
    text: str


@dataclass(frozen=True)
class TtsSynthesisOptions:
    backend_api_url: str
    character_id: str
    character_display_name: str
    language_code: str
    tone_id: str
    tone_display_name: str
    pth_model_path: str
    ckpt_model_path: str
    reference_audio_path: str
    reference_text: str
    split_mode: str
    synthesis_rate: float
    temperature: float


@dataclass(frozen=True)
class TtsSegmentRequest:
    contract_version: int
    request_id: str
    queue_token: str
    segment: TtsSegment
    synthesis: TtsSynthesisOptions


@dataclass(frozen=True)
class ModelValidationIssue:
    field: str
    message: str


@dataclass(frozen=True)
class TtsModelValidationRequest:
    contract_version: int
    request_id: str
    synthesis: TtsSynthesisOptions


def parse_tts_segment_request(payload: dict[str, Any]) -> TtsSegmentRequest:
    segment_payload = _read_object(payload, "segment")
    synthesis_payload = _read_object(payload, "synthesis")

    session_id = _read_string(segment_payload, "sessionId", "session_id") or _read_string(payload, "sessionId", "session_id")
    segment_id = _read_string(segment_payload, "segmentId", "segment_id") or _read_string(payload, "segmentId", "segment_id")
    text = _read_string(segment_payload, "text").strip()

    if not session_id:
        raise ValueError("Missing sessionId.")

    if not segment_id:
        raise ValueError("Missing segmentId.")

    if not text:
        raise ValueError("Segment text is empty.")

    synthesis_rate = _read_float(synthesis_payload, 1.0, "synthesisRate", "synthesis_rate")
    temperature = _read_float(synthesis_payload, 1.0, "temperature")
    _validate_synthesis_parameters(synthesis_rate, temperature)

    return TtsSegmentRequest(
        contract_version=_read_int(payload, 1, "contractVersion", "contract_version"),
        request_id=_read_string(payload, "requestId", "request_id"),
        queue_token=_read_string(payload, "queueToken", "queue_token"),
        segment=TtsSegment(
            session_id=session_id,
            segment_id=segment_id,
            index=_read_int(segment_payload, 0, "index"),
            text=text,
        ),
        synthesis=TtsSynthesisOptions(
            backend_api_url=_read_string(synthesis_payload, "backendApiUrl", "backend_api_url"),
            character_id=_read_string(synthesis_payload, "characterId", "character_id"),
            character_display_name=_read_string(synthesis_payload, "characterDisplayName", "character_display_name"),
            language_code=_read_string(synthesis_payload, "languageCode", "language_code") or "zh",
            tone_id=_read_string(synthesis_payload, "toneId", "tone_id"),
            tone_display_name=_read_string(synthesis_payload, "toneDisplayName", "tone_display_name"),
            pth_model_path=_read_string(synthesis_payload, "pthModelPath", "pth_model_path"),
            ckpt_model_path=_read_string(synthesis_payload, "ckptModelPath", "ckpt_model_path"),
            reference_audio_path=_read_string(synthesis_payload, "referenceAudioPath", "reference_audio_path"),
            reference_text=_read_string(synthesis_payload, "referenceText", "reference_text"),
            split_mode=_read_string(synthesis_payload, "splitMode", "split_mode") or "punctuation",
            synthesis_rate=synthesis_rate,
            temperature=temperature,
        ),
    )


def parse_tts_model_validation_request(payload: dict[str, Any]) -> TtsModelValidationRequest:
    synthesis_payload = _read_object(payload, "synthesis")
    if not synthesis_payload:
        synthesis_payload = payload

    synthesis_rate = _read_float(synthesis_payload, 1.0, "synthesisRate", "synthesis_rate")
    temperature = _read_float(synthesis_payload, 1.0, "temperature")
    _validate_synthesis_parameters(synthesis_rate, temperature)

    return TtsModelValidationRequest(
        contract_version=_read_int(payload, 1, "contractVersion", "contract_version"),
        request_id=_read_string(payload, "requestId", "request_id"),
        synthesis=TtsSynthesisOptions(
            backend_api_url=_read_string(synthesis_payload, "backendApiUrl", "backend_api_url"),
            character_id=_read_string(synthesis_payload, "characterId", "character_id"),
            character_display_name=_read_string(synthesis_payload, "characterDisplayName", "character_display_name"),
            language_code=_read_string(synthesis_payload, "languageCode", "language_code") or "zh",
            tone_id=_read_string(synthesis_payload, "toneId", "tone_id"),
            tone_display_name=_read_string(synthesis_payload, "toneDisplayName", "tone_display_name"),
            pth_model_path=_read_string(synthesis_payload, "pthModelPath", "pth_model_path"),
            ckpt_model_path=_read_string(synthesis_payload, "ckptModelPath", "ckpt_model_path"),
            reference_audio_path=_read_string(synthesis_payload, "referenceAudioPath", "reference_audio_path"),
            reference_text=_read_string(synthesis_payload, "referenceText", "reference_text"),
            split_mode=_read_string(synthesis_payload, "splitMode", "split_mode") or "punctuation",
            synthesis_rate=synthesis_rate,
            temperature=temperature,
        ),
    )


def validate_synthesis_options(synthesis: TtsSynthesisOptions) -> list[ModelValidationIssue]:
    issues: list[ModelValidationIssue] = []
    _append_required_file_issue(issues, "pthModelPath", synthesis.pth_model_path, {".pth"})
    _append_required_file_issue(issues, "ckptModelPath", synthesis.ckpt_model_path, {".ckpt"})
    _append_required_file_issue(
        issues,
        "referenceAudioPath",
        synthesis.reference_audio_path,
        {".wav", ".mp3"},
    )

    if not synthesis.reference_text:
        issues.append(ModelValidationIssue("referenceText", "Missing referenceText."))

    return issues


def _validate_synthesis_parameters(synthesis_rate: float, temperature: float) -> None:
    if synthesis_rate < 0.6 or synthesis_rate > 1.5:
        raise ValueError("synthesisRate must be between 0.6 and 1.5.")

    if temperature < 0.3 or temperature > 1.3:
        raise ValueError("temperature must be between 0.3 and 1.3.")


def _append_required_file_issue(
    issues: list[ModelValidationIssue],
    field_name: str,
    file_path: str,
    allowed_suffixes: set[str],
) -> None:
    if not file_path:
        issues.append(ModelValidationIssue(field_name, f"Missing {field_name}."))
        return

    path = Path(file_path)
    suffix = path.suffix.lower()
    if suffix not in allowed_suffixes:
        allowed = ", ".join(sorted(allowed_suffixes))
        issues.append(ModelValidationIssue(field_name, f"{field_name} must use one of: {allowed}."))
        return

    if not path.is_file():
        issues.append(ModelValidationIssue(field_name, f"{field_name} does not exist: {file_path}"))


def _read_object(payload: dict[str, Any], key: str) -> dict[str, Any]:
    value = payload.get(key, {})
    return value if isinstance(value, dict) else {}


def _read_string(payload: dict[str, Any], *keys: str) -> str:
    for key in keys:
        value = payload.get(key)
        if value is None:
            continue

        return str(value).strip()

    return ""


def _read_int(payload: dict[str, Any], default: int, *keys: str) -> int:
    for key in keys:
        value = payload.get(key)
        if value is None:
            continue

        try:
            return int(value)
        except (TypeError, ValueError):
            return default

    return default


def _read_float(payload: dict[str, Any], default: float, *keys: str) -> float:
    for key in keys:
        value = payload.get(key)
        if value is None:
            continue

        try:
            return float(value)
        except (TypeError, ValueError):
            return default

    return default
