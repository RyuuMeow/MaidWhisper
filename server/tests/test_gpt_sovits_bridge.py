from __future__ import annotations

import unittest
from io import BytesIO
from unittest import mock
from urllib import error as url_error
from urllib import request as url_request

from src.bridges import gpt_sovits_bridge


class GptSovitsBridgeHttpTests(unittest.TestCase):
    def test_http_error_includes_upstream_response_body(self) -> None:
        def fail_with_body(request: url_request.Request, timeout: float) -> object:
            raise url_error.HTTPError(
                url=request.full_url,
                code=400,
                msg="Bad Request",
                hdrs={},
                fp=BytesIO(b'{"message":"reference audio path is invalid"}'),
            )

        request = url_request.Request("http://127.0.0.1:9880/tts", method="POST")
        with mock.patch.object(gpt_sovits_bridge.url_request, "urlopen", fail_with_body):
            with self.assertRaises(RuntimeError) as context:
                gpt_sovits_bridge._open_request(request, 1.0, bAllowJson=False)

        message = str(context.exception)
        self.assertIn("HTTP 400", message)
        self.assertIn("reference audio path is invalid", message)


if __name__ == "__main__":
    unittest.main()
