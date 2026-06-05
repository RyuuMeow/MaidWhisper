from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from src.api.tts_contract import (
    parse_tts_model_validation_request,
    parse_tts_segment_request,
    validate_synthesis_options,
)


def make_segment_payload() -> dict:
    return {
        "contractVersion": 1,
        "requestId": "request-1",
        "queueToken": "queue-1",
        "segment": {
            "sessionId": "session-1",
            "segmentId": "segment-1",
            "index": 2,
            "text": " Hello ",
        },
        "synthesis": {
            "backendApiUrl": "http://127.0.0.1:8000",
            "characterId": "alice",
            "languageCode": "ja",
            "toneId": "normal",
            "splitMode": "mixed_pause",
            "synthesisRate": 1.25,
            "temperature": 0.8,
        },
    }


class TtsSegmentRequestTests(unittest.TestCase):
    def test_parses_client_camel_case_contract(self) -> None:
        request = parse_tts_segment_request(make_segment_payload())

        self.assertEqual(request.contract_version, 1)
        self.assertEqual(request.request_id, "request-1")
        self.assertEqual(request.queue_token, "queue-1")
        self.assertEqual(request.segment.session_id, "session-1")
        self.assertEqual(request.segment.segment_id, "segment-1")
        self.assertEqual(request.segment.index, 2)
        self.assertEqual(request.segment.text, "Hello")
        self.assertEqual(request.synthesis.language_code, "ja")
        self.assertEqual(request.synthesis.synthesis_rate, 1.25)
        self.assertEqual(request.synthesis.temperature, 0.8)

    def test_accepts_snake_case_aliases_and_defaults(self) -> None:
        request = parse_tts_segment_request(
            {
                "contract_version": 2,
                "request_id": "request-2",
                "queue_token": "queue-2",
                "segment": {
                    "session_id": "session-2",
                    "segment_id": "segment-2",
                    "text": "Text",
                },
                "synthesis": {},
            }
        )

        self.assertEqual(request.contract_version, 2)
        self.assertEqual(request.request_id, "request-2")
        self.assertEqual(request.queue_token, "queue-2")
        self.assertEqual(request.synthesis.language_code, "zh")
        self.assertEqual(request.synthesis.split_mode, "punctuation")
        self.assertEqual(request.synthesis.synthesis_rate, 1.0)
        self.assertEqual(request.synthesis.temperature, 1.0)

    def test_rejects_incomplete_segment(self) -> None:
        for missing_key, expected_message in (
            ("sessionId", "Missing sessionId."),
            ("segmentId", "Missing segmentId."),
            ("text", "Segment text is empty."),
        ):
            with self.subTest(missing_key=missing_key):
                payload = make_segment_payload()
                payload["segment"].pop(missing_key)
                with self.assertRaisesRegex(ValueError, expected_message):
                    parse_tts_segment_request(payload)

    def test_rejects_out_of_range_generation_parameters(self) -> None:
        for field_name, value, expected_message in (
            ("synthesisRate", 0.59, "synthesisRate must be between 0.6 and 1.5."),
            ("synthesisRate", 1.51, "synthesisRate must be between 0.6 and 1.5."),
            ("temperature", 0.29, "temperature must be between 0.3 and 1.3."),
            ("temperature", 1.31, "temperature must be between 0.3 and 1.3."),
        ):
            with self.subTest(field_name=field_name, value=value):
                payload = make_segment_payload()
                payload["synthesis"][field_name] = value
                with self.assertRaisesRegex(ValueError, expected_message):
                    parse_tts_segment_request(payload)


class ModelValidationTests(unittest.TestCase):
    def test_accepts_complete_local_model_assets(self) -> None:
        with tempfile.TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            pth_path = root / "character.pth"
            ckpt_path = root / "character.ckpt"
            audio_path = root / "reference.wav"
            for path in (pth_path, ckpt_path, audio_path):
                path.touch()

            request = parse_tts_model_validation_request(
                {
                    "requestId": "validate-1",
                    "synthesis": {
                        "pthModelPath": str(pth_path),
                        "ckptModelPath": str(ckpt_path),
                        "referenceAudioPath": str(audio_path),
                        "referenceText": "Reference text",
                    },
                }
            )

            self.assertEqual(validate_synthesis_options(request.synthesis), [])

    def test_reports_missing_model_assets(self) -> None:
        request = parse_tts_model_validation_request({"synthesis": {}})
        issues = validate_synthesis_options(request.synthesis)

        self.assertEqual(
            {issue.field for issue in issues},
            {"pthModelPath", "ckptModelPath", "referenceAudioPath", "referenceText"},
        )


if __name__ == "__main__":
    unittest.main()
