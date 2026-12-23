"""Validate and package the public native release; never read or bundle game assets."""
import ctypes
import hashlib
import re
import shutil
import struct
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

root = Path(__file__).resolve().parents[1]
binary = root / 'build/Release/TrueFastTravel.asi'
data = binary.read_bytes()
assert data[:2] == b'MZ'
pe = struct.unpack_from('<I', data, 0x3c)[0]
assert data[pe:pe+4] == b'PE\0\0'
assert struct.unpack_from('<H', data, pe+4)[0] == 0x8664, 'Expected Windows x64'
assert struct.unpack_from('<H', data, pe+22)[0] & 0x2000, 'Expected a DLL'
plugin = ctypes.CDLL(str(binary))
entry = plugin.vise_plugin_init
entry.argtypes = [ctypes.c_void_p, ctypes.c_void_p]
entry.restype = ctypes.c_int
assert entry(None, None) == 2, 'Expected ABI mismatch for a null host'
assert plugin.vise_plugin_shutdown
version = re.search(r'version\[\]="([^"]+)"', (root / 'src/version.hpp').read_text())[1]
slug = version.replace(' ', '-')
dist = root / 'dist'
dist.mkdir(exist_ok=True)
standalone = dist / 'TrueFastTravel.asi'
shutil.copy2(binary, standalone)
output = dist / f'TrueFastTravel-{slug}.zip'
with ZipFile(output, 'w', ZIP_DEFLATED) as archive:
    archive.write(binary, 'plugins/TrueFastTravel.asi')
    for name in ['README.md', 'LICENSE', 'THIRD_PARTY_NOTICES.md', 'CHANGELOG.md']:
        archive.write(root / name, name)
    archive.write(root / 'third_party/vise/LICENSE', 'licenses/VISE-LICENSE.txt')
    for notice in sorted((root / 'third_party/ttpf').glob('*.txt')):
        archive.write(notice, 'licenses/ttpf/' + notice.name)
    archive.writestr('INSTALL.txt',
        'TrueFastTravel ' + version + '\n'
        'Close the game. Extract this ZIP into the VISE directory.\n'
        'Tested Larp host: extract into <Larp installation>\\bin\\.\n'
        'Result: <Larp installation>\\bin\\plugins\\TrueFastTravel.asi\n'
        'Keep your existing TrueFastTravel.ini. No INI/progress file is bundled.\n'
        'Start the game, load a save, open the map on foot and choose Fast Travel on a Travel Point.\n'
        'See README.md for dependencies, controls, discovery mode and limitations.\n')
with ZipFile(output) as archive:
    assert archive.testzip() is None
    assert archive.read('plugins/TrueFastTravel.asi') == data
    assert all(Path(n).suffix.lower() in {'.asi', '.md', '.txt'} or n == 'LICENSE'
               for n in archive.namelist())
    assert not any(Path(n).suffix.lower() in {'.png', '.jpg', '.ppm', '.ttpf', '.rpf', '.ini', '.luau'}
                   for n in archive.namelist())
checksums = dist / 'SHA256SUMS.txt'
checksums.write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest() + '  ' + p.name + '\n'
                             for p in [standalone, output]), encoding='ascii')
print('Verified x64 ASI, VISE exports, null-host rejection and asset-free release ZIP.')
print(standalone)
print(output)
print(checksums)
