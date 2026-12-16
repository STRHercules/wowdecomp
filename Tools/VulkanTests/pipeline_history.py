"""Run the Vulkan draw/readback fixture with isolated cold, warm and invalid caches."""
from pathlib import Path
import re
import subprocess
import sys
import tempfile


def verify(executable, shaders):
    with tempfile.TemporaryDirectory() as folder:
        cache = Path(folder) / 'Cache' / 'Wow64-Vulkan-v1.bin'

        def run(label):
            result = subprocess.run([executable, shaders], cwd=folder, check=True,
                                    stdout=subprocess.PIPE, text=True, timeout=90)
            for line in result.stdout.splitlines():
                if 'pipeline history' in line or 'prewarmed' in line or 'damaged pipeline' in line:
                    print(label, line)
            return result.stdout

        cold = run('cold')
        assert 'Deferred rigid retry passed' in cold
        saved = re.search(r'history saved: ([1-9]\d*) recipes', cold)
        assert saved and 'prewarmed' not in cold
        wide = cache.with_name('Wow64-Vulkan-wide-v1.bin')
        original = wide.read_bytes()
        # Simulate upgrading from the smaller history without losing rollback.
        wide.rename(cache)
        run('legacy')
        assert wide.exists() and cache.read_bytes() == original
        cache = wide
        original = cache.read_bytes()
        warm = run('warm')
        assert 'Deferred rigid retry passed' not in warm
        assert f'prewarmed {saved[1]} pipelines' in warm
        for label, data in [('truncated', original[:17]), ('driver', original[:12] +
                            bytes([original[12] ^ 1]) + original[13:]),
                            ('corrupt', original[:-1] + bytes([original[-1] ^ 1]))]:
            cache.write_bytes(data)
            out = run(label)
            assert 'damaged pipeline cache' in out and 'prewarmed' not in out
            assert 'history saved' in out


if __name__ == '__main__':
    verify(Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve())
