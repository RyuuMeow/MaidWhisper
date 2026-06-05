# MaidWhisper Server

Standard-library HTTP server for the MaidWhisper Client. It exposes one request
contract across the development mock engine and the GPT-SoVITS adapter.

```powershell
python server/run_server.py --host 127.0.0.1 --port 8000
```

Real GPT-SoVITS bridge mode:

```powershell
python server/run_server.py --engine gpt-sovits --gpt-sovits-script server\src\bridges\gpt_sovits_bridge.py --gpt-sovits-url http://127.0.0.1:9880
```

The bridge script is executed once per segment:

```powershell
python path\to\bridge.py --request-json server\mock-cache\requests\session_seg.json --output-wav server\mock-cache\session_seg.wav
```

The bridge must read the request JSON and write the generated wav to `--output-wav`.
The server checks that `.pth`, `.ckpt`, reference audio, and reference text exist before
starting the bridge process.

The built-in bridge script defaults to a dry-run wav generator so the HTTP and
playback pipeline can be tested without a GPT-SoVITS runtime.
When `--gpt-sovits-url` or `MAIDWHISPER_GPT_SOVITS_URL` is provided, the bridge
calls the running GPT-SoVITS API:

- `GET /set_gpt_weights`
- `GET /set_sovits_weights`
- `POST /tts`

The server adapter avoids reloading the same `.ckpt` / `.pth` on every segment;
it only switches weights when the selected model path changes.

To call a real runtime, expose a callable and set:

```powershell
$env:MAIDWHISPER_GPT_SOVITS_PYTHONPATH = "path\to\your\gpt-sovits-wrapper"
$env:MAIDWHISPER_GPT_SOVITS_RUNTIME = "your_module:synthesize"
python server/run_server.py --engine gpt-sovits --gpt-sovits-script server\src\bridges\gpt_sovits_bridge.py
```

The callable can use either signature:

```python
def synthesize(request: dict, output_wav_path: str) -> None: ...
```

or:

```python
def synthesize(*, request: dict, request_json_path: str, output_wav_path: str) -> None: ...
```

Endpoints:

- `GET /health`
- `POST /v1/models/validate`
- `POST /v1/tts/segments`
- `POST /v1/tts/cancel`

The mock TTS endpoint generates a local `.wav` file under `server/mock-cache/` and returns an `audioPath` compatible with the C++ Client HTTP TTS contract.

## Segment TTS Contract

`POST /v1/tts/segments` accepts one segment at a time:

```json
{
  "contractVersion": 1,
  "requestId": "session-id:seg-000000",
  "sessionId": "session-id",
  "segmentId": "seg-000000",
  "segment": {
    "sessionId": "session-id",
    "segmentId": "seg-000000",
    "index": 0,
    "text": "Setup completed;"
  },
  "synthesis": {
    "characterId": "character-id",
    "characterDisplayName": "Maid",
    "languageCode": "zh",
    "toneId": "tone-001",
    "toneDisplayName": "Gentle",
    "pthModelPath": "models/character-id/zh/model.pth",
    "ckptModelPath": "models/character-id/zh/model.ckpt",
    "referenceAudioPath": "models/character-id/zh/gentle.wav",
    "referenceText": "歡迎回來。",
    "splitMode": "punctuation",
    "synthesisRate": 1.0,
    "temperature": 1.0
  }
}
```

The parser in `src/api/tts_contract.py` accepts both camelCase and snake_case
keys so the Python GPT-SoVITS layer can stay Pythonic while the current C++
Client remains compatible.

## Model Validation Contract

`POST /v1/models/validate` accepts the same `synthesis` object as segment TTS.
It checks `.pth`, `.ckpt`, reference audio, and reference text before a real
synthesis request enters the GPT-SoVITS queue:

```json
{
  "contractVersion": 1,
  "requestId": "validate-character-id-zh",
  "synthesis": {
    "pthModelPath": "models/character-id/zh/model.pth",
    "ckptModelPath": "models/character-id/zh/model.ckpt",
    "referenceAudioPath": "models/character-id/zh/gentle.wav",
    "referenceText": "歡迎回來。",
    "languageCode": "zh",
    "toneId": "tone-001",
    "synthesisRate": 1.0,
    "temperature": 1.0
  }
}
```

The response is:

```json
{
  "success": true,
  "message": "Model assets are valid.",
  "engineMode": "gpt-sovits"
}
```

In GPT-SoVITS bridge mode, the bridge receives the same data in snake_case with
an extra top-level `output_wav_path` field.

The response remains:

```json
{
  "success": true,
  "sessionId": "session-id",
  "segmentId": "seg-000000",
  "audioPath": "server/mock-cache/session-id_seg-000000.wav",
  "durationMs": 1200
}
```
