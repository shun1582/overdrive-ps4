#!/usr/bin/env python3
"""Build a native preview or OpenOrbis PS4 package. Commands use argument arrays."""
import argparse
import os
from pathlib import Path
import platform
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
SDK = Path(os.environ.get('OO_PS4_TOOLCHAIN', ROOT / 'vendor/openorbis')).resolve()
BUILD = ROOT / 'build'
DIST = ROOT / 'dist'
TITLE_ID = 'ODPS40001'
CONTENT_ID = f'IV0000-{TITLE_ID}_00-OVERDRIVEPS40000'

def run(args, cwd=ROOT):
    print('+', ' '.join(str(a) for a in args), flush=True)
    env = dict(os.environ)
    env['OO_PS4_TOOLCHAIN'] = str(SDK)
    env.setdefault('DOTNET_BUNDLE_EXTRACT_BASE_DIR', str(BUILD / 'pkgtool-runtime'))
    env.setdefault('ZIG_GLOBAL_CACHE_DIR', str(BUILD / 'zig-global-cache'))
    env.setdefault('ZIG_LOCAL_CACHE_DIR', str(BUILD / 'zig-local-cache'))
    subprocess.run([str(a) for a in args], cwd=cwd, env=env, check=True)

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('target', choices=['preview', 'ps4', 'diagnostic'])
    parser.add_argument('--prepare-only', action='store_true', help='Compile and prepare package files without signing')
    parser.add_argument('--entry-probe', action='store_true', help='Diagnostic only: bypass libc startup with a dedicated entry point')
    parser.add_argument('--sources', type=Path, help='Local JSON file with authorized package sources')
    args = parser.parse_args()
    if args.entry_probe and args.target != 'diagnostic':
        parser.error('--entry-probe is only supported for diagnostic')
    BUILD.mkdir(exist_ok=True)
    DIST.mkdir(exist_ok=True)
    page = (ROOT/'phone/index.html').read_text().replace('/*BUNDLE*/',(ROOT/'phone/bundle.js').read_text())
    (BUILD/'phone.h').write_text('static constexpr char phonePage[]=R"ODHTML('+page+')ODHTML";\n')
    flags = []
    if args.sources:
        from local_catalog import configure
        configure(ROOT, args.sources)
        flags.append('-DOVERDRIVE_LOCAL')
    if args.target == 'preview':
        binary = BUILD / 'preview'
        run(['clang','-O2','-c','vendor/qr/qrcodegen.c','-o',BUILD/'qr-preview.o'])
        run(['clang++', *flags, '-std=c++17', '-O2', '-Wall', '-Wextra', '-Werror',
             'src/app.cpp', 'src/preview.cpp', 'src/image_decode.cpp', BUILD/'qr-preview.o', '-o', binary])
        for page in ('library', 'actions', 'diagnostics', 'details', 'search', 'filters', 'queue', 'confirm', 'grid', 'sidebar', 'settings', 'cleanup', 'installed', 'background','discover','scroll','history','shelves','studio','account','login','password','gallery','fullscreen','trailers','feature','ftp','fallback','controls','tour1','tour2','tour3','tour4','tour8','tour16','complete','sources','manage','import','guide7','guide8','guide5','guide6','guide9','guide10'):
            run([binary, DIST / f'{page}.ppm', page])
        return
    zig = Path(os.environ.get('ZIG', ROOT / 'vendor/zig/zig'))
    host = 'macos' if platform.system() == 'Darwin' else 'linux'
    tools = SDK / 'bin' / host
    required = [SDK / 'lib/crt1.o', SDK / 'lib/libc.a', tools / 'PkgTool.Core', zig]
    for path in required:
        if not path.is_file():
            raise SystemExit(f'Missing build dependency: {path}. See README.md.')
    diagnostic = args.target == 'diagnostic'
    title_id = 'ODDG40001' if diagnostic else TITLE_ID
    content_id = f'IV0000-{title_id}_00-OVERDRIVEPS40000'
    objects = []
    for name in (('main_smoke',) if diagnostic else ('app', 'main_ps4', 'services', 'image_decode', 'installer_auth')):
        obj = BUILD / f'{name}{"-entry" if args.entry_probe else ""}.o'
        target = 'x86_64-freebsd.12.0'
        run([zig, 'c++', *flags, '--target=' + target, '-std=c++17', '-O2', '-fPIC',
             '-funwind-tables', '-fstack-usage', '-fno-exceptions', '-fno-rtti', '-fno-stack-protector',
             '-nostdinc', '-isystem', SDK / 'include', '-isystem', SDK / 'include/c++/v1',
             '-D__PS4__', '-U__FreeBSD__', '-D__FreeBSD__=12',
             *(['-DENTRY_PROBE'] if args.entry_probe else []), '-Wall', '-Wextra', '-Werror',
             *(['-mno-red-zone', '-mgeneral-regs-only'] if name == 'installer_auth' else []),
             '-c', ROOT / f'src/{name}.cpp', '-o', obj])
        objects.append(obj)
    if not diagnostic:
        obj = BUILD / 'qr.o'
        run([zig,'cc','--target=x86_64-freebsd.12.0','-DNDEBUG','-fshort-wchar','-O2','-fPIC','-fno-stack-protector',
             '-nostdinc','-isystem',SDK/'include','-c',ROOT/'vendor/qr/qrcodegen.c','-o',obj])
        objects.append(obj)
        obj = BUILD / 'monocypher.o'
        run([zig, 'cc', '--target=x86_64-freebsd.12.0', '-O2','-fPIC','-fno-stack-protector',
             '-nostdinc','-isystem',SDK/'include','-c',ROOT/'vendor/monocypher/monocypher.c','-o',obj])
        objects.append(obj)
    if args.entry_probe:
        obj = BUILD / 'entry_probe.o'
        run([zig, 'cc', '--target=x86_64-freebsd.12.0', '-c', ROOT / 'src/entry_probe.S', '-o', obj])
        objects.append(obj)
    elf = BUILD / ('entry-test.elf' if args.entry_probe else 'boot-test.elf' if diagnostic else 'overdrive-ps4.elf')
    run([zig, 'ld.lld', '-m', 'elf_x86_64', '-pie',
         '--script=' + str(SDK / 'link.x'), '--eh-frame-hdr',
         *(['--entry=overdrive_entry_probe'] if args.entry_probe else []),
         '-L' + str(SDK / 'lib'), SDK / 'lib/crt1.o', *objects,
         '-lc', '-lkernel', '-lSceVideoOut', '-lScePad', '-lSceUserService',
         *([] if diagnostic else ['-lSceSystemService', '-lSceHttp', '-lSceSsl', '-lSceNet','-lSceNetCtl', '-lSceSysmodule', '-lm']), '-o', elf])
    package = BUILD / ('entry-package' if args.entry_probe else 'diagnostic-package' if diagnostic else 'package')
    (package / 'sce_sys').mkdir(parents=True, exist_ok=True)
    fself = tools / ('create-fself-macos' if host == 'macos' else 'create-fself')
    # Match the supplied FPKGi v1.10 executable PAID; v037/v038 identities were rejected.
    # Keep standalone diagnostic probes on their original identity.
    paid = '0x3800000000000011' if diagnostic else '0x3100000000000001'
    run([fself, '-in=' + elf.name, '-out=' + elf.with_suffix('.oelf').name,
         '--eboot', str(package / 'eboot.bin'), '--paid', paid], cwd=BUILD)
    sfo = package / 'sce_sys/param.sfo'
    pkgtool = tools / 'PkgTool.Core'
    if sfo.exists():
        sfo.unlink()  # Only this generated build output is replaced.
    run([pkgtool, 'sfo_new', sfo])
    version = '00.04' if diagnostic else '00.51'
    entries = {
        'APP_TYPE': ('Integer', 4, '1'), 'APP_VER': ('Utf8', 8, version),
        'ATTRIBUTE': ('Integer', 4, '0'), 'CATEGORY': ('Utf8', 4, 'gd'),
        'CONTENT_ID': ('Utf8', 48, content_id), 'DOWNLOAD_DATA_SIZE': ('Integer', 4, '0'),
        'SYSTEM_VER': ('Integer', 4, '0'), 'TITLE': ('Utf8', 128, 'Overdrive PS4 Entry Test' if args.entry_probe else 'Overdrive PS4 Boot Test' if diagnostic else 'Overdrive Store'),
        'TITLE_ID': ('Utf8', 12, title_id), 'VERSION': ('Utf8', 8, version),
    }
    for name, (kind, size, value) in entries.items():
        run([pkgtool, 'sfo_setentry', sfo, name, '--type', kind, '--maxsize', size, '--value', value])
    shutil.copy2(ROOT / 'assets/startup.png', package / 'sce_sys/pic1.png')
    shutil.copy2(ROOT / 'assets/icon-overdrive.png', package / 'sce_sys/icon0.png')
    # OpenOrbis compatibility modules are required by the system loader even
    # when the application's libc is statically linked. Missing FIOS2 caused
    # PRX_SCE_MODULE_LOAD_ERROR in the console trace before app logging.
    (package / 'sce_module').mkdir(exist_ok=True)
    for module in ('libc.prx', 'libSceFios2.prx'):
        shutil.copy2(SDK / 'src/modules' / module, package / 'sce_module' / module)
    extras = []
    if not diagnostic:
        for asset in sorted((ROOT / 'assets/discover').glob('*.jpg')):
            shutil.copy2(asset, package / asset.name)
            extras.append(asset.name)
    run([tools / 'create-gp4' , '-out', 'prototype.gp4', '--content-id=' + content_id,
         '--files', 'eboot.bin sce_sys/param.sfo sce_sys/icon0.png sce_sys/pic1.png sce_module/libc.prx sce_module/libSceFios2.prx' + ''.join(' ' + name for name in extras)], cwd=package)
    if args.prepare_only:
        return
    output = DIST / 'entry-test' if args.entry_probe else DIST
    output.mkdir(exist_ok=True)
    run([pkgtool, 'pkg_build', package / 'prototype.gp4', output])
    run([pkgtool, 'pkg_validate', output / f'{content_id}.pkg'])

if __name__ == '__main__':
    main()
