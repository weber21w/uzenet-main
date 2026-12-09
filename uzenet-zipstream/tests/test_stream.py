"""Exercise the real curl callback against fragmented ZIP streams, without networking."""
import io
from pathlib import Path
import random
import subprocess
import tempfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
with tempfile.TemporaryDirectory(prefix="zipstream-test-") as directory:
    tmp = Path(directory)
    harness = tmp / "stream.c"
    harness.write_text(r'''
#define main zipstream_daemon_main
#include "uzenet-zipstream-server.c"
#undef main
int main(int argc, char **argv) {
    if (argc != 3) return 3;
    FILE *input = fopen(argv[1], "rb");
    size_t chunk = strtoul(argv[2], NULL, 10);
    unsigned char *buf = malloc(chunk);
    if (!input || !buf || !chunk) return 3;
    ctx_t ctx = {0};
    ctx.client = STDOUT_FILENO;
    ctx.hdr_needed = 30;
    size_t n;
    while ((n = fread(buf, 1, chunk, input))) {
        if (curl_cb(buf, 1, n, &ctx) != n) return 1;
    }
    fclose(input);
    free(buf);
    return ctx.state == 2 ? 0 : 2;
}
''')
    binary = tmp / "stream"
    subprocess.run([
        "cc", "-O2", "-pthread", "-I" + str(ROOT),
        "-I" + str(ROOT.parent / "third_party/miniz"),
        "-I" + str(ROOT.parent / "uzenet-tunnel"), str(harness),
        str(ROOT.parent / "third_party/miniz/miniz.c"),
        str(ROOT.parent / "uzenet-tunnel/uzenet-tunnel.c"),
        "-lcurl", "-o", str(binary),
    ], check=True)
    rng = random.Random(47)
    for payload in (b"", b"radio" * 40000, rng.randbytes(180000)):
        archive = io.BytesIO()
        with zipfile.ZipFile(archive, "w", compression=zipfile.ZIP_DEFLATED) as z:
            info = zipfile.ZipInfo("long-name-" * 30 + ".bin")
            info.compress_type = zipfile.ZIP_DEFLATED
            info.extra = b"\xff\xff\x04\x00test"
            z.writestr(info, payload)
            z.writestr("second-entry", b"must not be returned")
        source = tmp / "input.zip"
        source.write_bytes(archive.getvalue())
        for chunk in (1, 7, 4096, 65536, len(archive.getvalue())):
            result = subprocess.run([str(binary), str(source), str(chunk)],
                                    capture_output=True, check=True)
            assert result.stdout == payload, (len(payload), chunk, len(result.stdout))
    source.write_bytes(b"not a zip" * 20)
    assert subprocess.run([str(binary), str(source), "7"], capture_output=True).returncode != 0
print("PASS: miniz streaming, fragmented headers, dictionary wrap, large chunks and first-entry isolation")
