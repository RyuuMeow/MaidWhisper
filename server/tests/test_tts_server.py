from __future__ import annotations

import tempfile
import unittest
from pathlib import Path

from src.ai.gpt_sovits_adapter import GptSovitsAdapter
from src.ai.mock_tts_engine import MockTtsEngine
from src.api.tts_server import CancellationRegistry, build_tts_engine


def make_segment_payload(
    pth_model_path: str = __file__,
    ckpt_model_path: str = __file__,
    reference_audio_path: str = __file__,
) -> dict:
    return {
        "contractVersion": 1,
        "requestId": "request-1",
        "queueToken": "queue-1",
        "segment": {
            "sessionId": "session-1",
            "segmentId": "seg-000001",
            "index": 1,
            "text": "Hello",
        },
        "synthesis": {
            "characterId": "alice",
            "languageCode": "ja",
            "toneId": "normal",
            "splitMode": "punctuation",
            "pthModelPath": pth_model_path,
            "ckptModelPath": ckpt_model_path,
            "referenceAudioPath": reference_audio_path,
            "referenceText": "Reference text",
        },
    }


class CancellationRegistryTests(unittest.TestCase):
    def test_cancellation_is_scoped_by_session_and_queue_token(self) -> None:
        registry = CancellationRegistry()
        registry.cancel_queue_token("session-1", "queue-1")

        self.assertTrue(registry.is_queue_token_cancelled("session-1", "queue-1"))
        self.assertFalse(registry.is_queue_token_cancelled("session-1", "queue-2"))
        self.assertFalse(registry.is_queue_token_cancelled("session-2", "queue-1"))

    def test_empty_identifiers_are_ignored(self) -> None:
        registry = CancellationRegistry()
        registry.cancel_queue_token("", "queue-1")
        registry.cancel_queue_token("session-1", "")

        self.assertFalse(registry.is_queue_token_cancelled("", "queue-1"))
        self.assertFalse(registry.is_queue_token_cancelled("session-1", ""))

    def test_oldest_cancellation_is_pruned_when_registry_reaches_capacity(self) -> None:
        registry = CancellationRegistry(max_entries=2)
        registry.cancel_queue_token("session-1", "queue-1")
        registry.cancel_queue_token("session-1", "queue-2")
        registry.cancel_queue_token("session-1", "queue-3")

        self.assertFalse(registry.is_queue_token_cancelled("session-1", "queue-1"))
        self.assertTrue(registry.is_queue_token_cancelled("session-1", "queue-2"))
        self.assertTrue(registry.is_queue_token_cancelled("session-1", "queue-3"))

    def test_duplicate_cancellation_refreshes_pruning_order(self) -> None:
        registry = CancellationRegistry(max_entries=2)
        registry.cancel_queue_token("session-1", "queue-1")
        registry.cancel_queue_token("session-1", "queue-2")
        registry.cancel_queue_token("session-1", "queue-1")
        registry.cancel_queue_token("session-1", "queue-3")

        self.assertTrue(registry.is_queue_token_cancelled("session-1", "queue-1"))
        self.assertFalse(registry.is_queue_token_cancelled("session-1", "queue-2"))
        self.assertTrue(registry.is_queue_token_cancelled("session-1", "queue-3"))

    def test_rejects_non_positive_capacity(self) -> None:
        with self.assertRaisesRegex(ValueError, "max_entries must be positive"):
            CancellationRegistry(max_entries=0)


class EngineFactoryTests(unittest.TestCase):
    def test_builds_mock_engine_without_external_dependencies(self) -> None:
        with tempfile.TemporaryDirectory() as temporary_directory:
            engine = build_tts_engine(
                engine_mode="mock",
                cache_dir=Path(temporary_directory),
                gpt_sovits_script="",
                gpt_sovits_python="",
                gpt_sovits_timeout=180,
                gpt_sovits_url="",
                cancellation_registry=CancellationRegistry(),
            )

            self.assertIsInstance(engine, MockTtsEngine)

    def test_rejects_gpt_sovits_engine_without_bridge_script(self) -> None:
        with tempfile.TemporaryDirectory() as temporary_directory:
            with self.assertRaisesRegex(
                ValueError,
                "--gpt-sovits-script is required when --engine gpt-sovits.",
            ):
                build_tts_engine(
                    engine_mode="gpt-sovits",
                    cache_dir=Path(temporary_directory),
                    gpt_sovits_script="",
                    gpt_sovits_python="",
                    gpt_sovits_timeout=180,
                    gpt_sovits_url="",
                    cancellation_registry=CancellationRegistry(),
                )


class GptSovitsAdapterCacheTests(unittest.TestCase):
    def test_recreates_cache_directories_after_external_cleanup(self) -> None:
        with tempfile.TemporaryDirectory() as temporary_directory:
            root = Path(temporary_directory)
            cache_dir = root / "cache"
            adapter = GptSovitsAdapter(
                cache_dir=cache_dir,
                bridge_script_path=Path(__file__),
                python_executable="python",
            )
            pth_path = root / "model.pth"
            ckpt_path = root / "model.ckpt"
            reference_audio_path = root / "reference.wav"
            pth_path.touch()
            ckpt_path.touch()
            reference_audio_path.touch()

            for path in sorted(cache_dir.rglob("*"), reverse=True):
                if path.is_file():
                    path.unlink()
                else:
                    path.rmdir()
            cache_dir.rmdir()

            def write_output(command: list[str], timeout_seconds: int) -> object:
                output_path = Path(command[command.index("--output-wav") + 1])
                MockTtsEngine._write_tone_wave(output_path, 800, "seg-000001")
                return object()

            adapter._run_bridge_command = write_output  # type: ignore[method-assign]
            result = adapter.synthesize_segment(
                make_segment_payload(
                    pth_model_path=str(pth_path),
                    ckpt_model_path=str(ckpt_path),
                    reference_audio_path=str(reference_audio_path),
                )
            )

            self.assertTrue((cache_dir / "requests" / "session-1_seg-000001.json").exists())
            self.assertTrue(result.audio_path.exists())


if __name__ == "__main__":
    unittest.main()
