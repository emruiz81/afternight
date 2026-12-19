# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Make a checkout ready to configure: every dependency installed where the CMake build finds it, every tool checked.

One command, run once per machine and again after a version moves:

    python build/scripts/tools/bootstrap.py                  every step of the default set
    python build/scripts/tools/bootstrap.py --vcpkg --qt     the steps named, in the order below
    python build/scripts/tools/bootstrap.py --dry-run        what it would run, without running it

The steps, in the order they run:

* `--system` (Linux) installs the distribution packages the build links and builds with, through apt;
* `--vcpkg` bootstraps the vcpkg submodule's tool when it is not the release the checkout names, and installs the root
  manifest (vcpkg.json) into vcpkg_installed/<triplet> - the host's general triplet unless `--triplet` names another,
  such as continuous integration's release-only one;
* `--raw` installs the private RAW stack's manifest (build/vcpkg/raw) for its own triplet, into the tree beside it;
* `--opencl` (Windows, never by default) installs the OpenCL proof backend's SDK from build/vcpkg/opencl the same way;
* `--qt` installs Qt, the version and the package build/versions.json name, into Qt6/ with a pinned aqtinstall;
* `--python` installs the bundled Python runtime - python-build-standalone's build, verified against its SHA-256 - into
  python/python/tools_msvc or tools_linux, with the pinned packages and PySide6, and on Windows its standard library as
  python/python<version>.zip;
* `--tsan-onetbb` (Linux, never by default) builds the oneTBB the installed headers declare, instrumented with
  ThreadSanitizer, into build/tsan-onetbb, where the linux-tsan preset finds it; and
* `--tools` checks the tools the build and its checks run - CMake at the minimum build/versions.json names, Ninja, the
  compilers, clang-format of the pinned major, and Inno Setup on Windows - and on Linux installs clang-format and
  clang-tidy of the pinned major and Doxygen where they are missing, and the pinned appimagetool and AppImage runtime
  where either is missing or is another build, such as the newest of its day an earlier packager downloaded.

`--all`, the default, is every step but `--opencl` and `--tsan-onetbb`. Configure never installs anything: it finds what
this tool installed. Every version outside vcpkg is written once, in build/versions.json, which CMake and the checks read
too; an archive this tool downloads is refused unless its SHA-256 is the one written there.

A step whose result is already there at the versions named - Qt's package, the Python runtime's stamp - does nothing.
Exits 0 when every step it ran succeeded, 1 when one failed or a tool is missing or too old, 2 for a usage error.

Tests: build/scripts/tools/bootstrap_test.py
"""

from __future__ import annotations

import argparse
import dataclasses
import hashlib
import json
import os
import pathlib
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request

REPO_ROOT = pathlib.Path(__file__).resolve().parents[3]
VERSIONS = 'build/versions.json'

STEPS = ('system', 'vcpkg', 'raw', 'opencl', 'qt', 'python', 'tsan-onetbb', 'tools')
DEFAULT_STEPS = {
    'windows': ('vcpkg', 'raw', 'qt', 'python', 'tools'),
    'linux': ('system', 'vcpkg', 'raw', 'qt', 'python', 'tools'),
}

GENERAL_TRIPLET = {'windows': 'x64-windows', 'linux': 'x64-linux'}
RAW_TRIPLET = {'windows': 'x64-windows-raw', 'linux': 'x64-linux-raw'}
OPENCL_TRIPLET = 'x64-windows-opencl'
RAW_COMPILERS = ('/usr/bin/clang-21', '/usr/bin/clang++-21')
PYTHON_DIRECTORY = {'windows': 'python/python/tools_msvc', 'linux': 'python/python/tools_linux'}
PYSIDE_PACKAGES = ('PySide6', 'PySide6_Addons', 'PySide6_Essentials', 'shiboken6')
STAMP = '.bootstrap.json'
TSAN_ONETBB = 'build/tsan-onetbb'
# What the AppImage is made with, kept in installer/ under the names installer/linux_packager.sh looks for, each held by
# its digest to the build/versions.json entry named: appimagetool, and the runtime it writes at the head of the package,
# which it would otherwise download, the newest of the day, unchecked. (entry, what it is called, file, executable)
APPIMAGE_FILES = (('appimagetool', 'appimagetool', 'appimagetool-x86_64.AppImage', True),
                  ('appimage-runtime', 'AppImage runtime', 'appimage-runtime-x86_64', False))

# What the Linux build links and builds with from the distribution: the compilers, the libraries the engine and the
# suites take from it rather than from vcpkg, and Qt's X11, XCB and Wayland runtime.
SYSTEM_PACKAGES = (
    'build-essential', 'gdb', 'valgrind', 'lldb', 'libpng-dev', 'libjpeg-dev', 'libtiff-dev', 'libfftw3-dev',
    'libxcb1-dev', 'libopencv-dev', 'libexiv2-dev', 'libicu-dev', 'libgsl-dev', 'libtbb-dev', 'libgtest-dev', 'ffmpeg',
    'libavcodec-dev', 'libavformat-dev', 'libavfilter-dev', 'libswscale-dev', 'libavutil-dev', 'libvpl-dev',
    'liblz4-dev', 'libzstd-dev', 'libsodium-dev', 'zstd', 'mesa-common-dev', 'libgl1-mesa-dev', 'python3-pip',
    'python3-venv', 'libsqlite3-dev', 'pkg-config', 'curl', 'cmake', 'ninja-build', 'nasm', 'autoconf',
    'autoconf-archive', 'automake', 'libtool', 'libtool-bin', 'libx11-dev', 'libx11-xcb-dev', 'libxext-dev',
    'libxfixes-dev', 'libxi-dev', 'libxrender-dev', 'libxcb-glx0-dev', 'libxcb-keysyms1-dev', 'libxcb-image0-dev',
    'libxcb-shm0-dev', 'libxcb-icccm4-dev', 'libxcb-sync-dev', 'libxcb-xfixes0-dev', 'libxcb-shape0-dev',
    'libxcb-randr0-dev', 'libxcb-render-util0-dev', 'libxcb-xinerama0-dev', 'libxcb-xkb-dev', 'libxkbcommon-dev',
    'libxkbcommon-x11-dev', 'libglib2.0-0', 'libdbus-1-3', 'libnss3', 'libsm6', 'libice6', 'libfontconfig1',
    'libfreetype6', 'libxrandr2', 'libxcomposite1', 'libxcursor1', 'libxdamage1', 'libxinerama1', 'zlib1g',
    'libwayland-dev', 'libwayland-client0', 'libwayland-cursor0', 'libwayland-egl1', 'libx11-xcb1', 'libxcb1',
    'libxcb-util1', 'libxcb-icccm4', 'libxcb-randr0', 'libxcb-render0', 'libxcb-render-util0', 'libxcb-shape0',
    'libxcb-sync1', 'libxcb-xfixes0', 'libxcb-xinerama0', 'libxcb-xkb1', 'libxkbcommon0', 'libxkbcommon-x11-0',
    'libfuse2t64', 'clang', 'lld', 'clang-21', 'zip', 'unzip', 'tar', 'libxcb-cursor0', 'rsync', 'wget',
)


class Refused(Exception):
    """A step that cannot be taken here, with what to do about it."""


@dataclasses.dataclass
class Command:
    """One program run, as a person would type it."""

    argv: list
    cwd: str | None = None
    environment: dict = dataclasses.field(default_factory=dict)

    def text(self):
        prefix = ''.join('%s=%s ' % item for item in sorted(self.environment.items()))
        where = '(in %s) ' % self.cwd if self.cwd else ''
        return where + prefix + ' '.join(str(part) for part in self.argv)


@dataclasses.dataclass
class Action:
    """One step done here rather than by a program: a download checked against its digest, an archive unpacked."""

    description: str
    perform: object

    def text(self):
        return self.description


class Host:
    """What the bootstrap reads of the machine and does on it; a test replaces it."""

    def __init__(self, platform=None):
        self.platform = platform or ('windows' if os.name == 'nt' else 'linux')

    def which(self, name):
        return shutil.which(name)

    def exists(self, path):
        return os.path.exists(path)

    def sha256(self, path):
        """A file's SHA-256, or None when there is no such file."""
        return sha256_of(path) if os.path.isfile(path) else None

    def output(self, argv):
        """What a program prints, or None when it cannot be run."""
        try:
            completed = subprocess.run(argv, capture_output=True, text=True, timeout=120, check=False)
        except (OSError, subprocess.TimeoutExpired):
            return None
        return (completed.stdout or '') + (completed.stderr or '')

    def run(self, command):
        environment = dict(os.environ)
        environment.update(command.environment)
        return subprocess.run(command.argv, cwd=command.cwd, env=environment, check=False).returncode

    def download(self, url, destination):
        with urllib.request.urlopen(url, timeout=600) as response, open(destination, 'wb') as handle:
            shutil.copyfileobj(response, handle)

    def visual_studio(self):
        """The newest Visual Studio installation's folder, or None."""
        vswhere = os.path.join(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)'),
                               'Microsoft Visual Studio', 'Installer', 'vswhere.exe')
        if not os.path.exists(vswhere):
            return None
        found = self.output([vswhere, '-latest', '-prerelease', '-products', '*', '-property', 'installationPath'])
        found = (found or '').strip().splitlines()
        return found[0].strip() if found else None

    def inno_setup(self):
        """(ISCC's path, its version) of the Inno Setup 6 installed, or (None, None)."""
        if self.platform != 'windows':
            return None, None
        import winreg  # noqa: PLC0415 - Windows alone
        for hive in (winreg.HKEY_LOCAL_MACHINE, winreg.HKEY_CURRENT_USER):
            for key in (r'SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1',
                        r'SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1'):
                try:
                    with winreg.OpenKey(hive, key) as handle:
                        version = winreg.QueryValueEx(handle, 'DisplayVersion')[0]
                        location = winreg.QueryValueEx(handle, 'InstallLocation')[0]
                except OSError:
                    continue
                compiler = os.path.join(location, 'ISCC.exe')
                if os.path.exists(compiler):
                    return compiler, version
        return self.which('ISCC'), None


def read_versions(repo_root, relative=VERSIONS):
    path = pathlib.Path(repo_root) / relative
    try:
        return json.loads(path.read_text(encoding='utf-8'))
    except (OSError, ValueError) as error:
        raise Refused('%s cannot be read: %s' % (relative, error)) from error


def version_tuple(text):
    return tuple(int(part) for part in re.findall(r'\d+', text or ''))


def at_least(found, minimum):
    found = version_tuple(found)
    minimum = version_tuple(minimum)
    return found[:len(minimum)] >= minimum


def sha256_of(path):
    digest = hashlib.sha256()
    with open(path, 'rb') as handle:
        for block in iter(lambda: handle.read(1 << 20), b''):
            digest.update(block)
    return digest.hexdigest()


def verified_download(host, url, destination, expected):
    """Download `url` to `destination` and keep it only when its SHA-256 is `expected`."""
    host.download(url, destination)
    found = sha256_of(destination)
    if found != expected.lower():
        os.remove(destination)
        raise Refused('%s has the SHA-256 %s, not the %s build/versions.json names, so it is not the release meant; '
                      'nothing was installed from it' % (url, found, expected))


class Bootstrap:
    """The commands and actions of every step, for one checkout, one versions file and one host."""

    def __init__(self, repo_root, versions, host, triplet=None):
        self.repo = str(repo_root)
        self.versions = versions
        self.host = host
        self.platform = host.platform
        self.triplet = triplet or GENERAL_TRIPLET[self.platform]

    # ---- paths

    def path(self, *parts):
        return os.path.join(self.repo, *[piece for part in parts for piece in part.split('/')])

    def vcpkg_tool(self):
        return self.path('vcpkg', 'vcpkg.exe' if self.platform == 'windows' else 'vcpkg')

    def python_target(self):
        return self.path(PYTHON_DIRECTORY[self.platform])

    def python_program(self):
        if self.platform == 'windows':
            return os.path.join(self.python_target(), 'python.exe')
        return os.path.join(self.python_target(), 'bin', 'python3')

    # ---- the steps

    def system(self):
        if self.platform != 'linux':
            raise Refused('--system installs the Linux distribution packages; on Windows Visual Studio and the steps '
                          'below provide everything')
        return [Command(['sudo', 'apt-get', 'update', '-y']),
                Command(['sudo', 'apt-get', 'install', '-y'] + list(SYSTEM_PACKAGES))]

    def _vcpkg_ready(self):
        if not self.host.exists(self.path('vcpkg', 'scripts', 'buildsystems', 'vcpkg.cmake')):
            raise Refused('the vcpkg submodule is not checked out; run git submodule update --init')
        steps = []
        metadata = self.path('vcpkg', 'scripts', 'vcpkg-tool-metadata.txt')
        named = None
        try:
            named = re.search(r'^VCPKG_TOOL_RELEASE_TAG=(\S+)', pathlib.Path(metadata).read_text(encoding='utf-8'),
                              re.MULTILINE)
        except OSError:
            pass
        current = self.host.output([self.vcpkg_tool(), 'version']) if self.host.exists(self.vcpkg_tool()) else None
        if not (current and named and named.group(1) in current):
            if self.platform == 'windows':
                steps.append(Command(['cmd', '/c', self.path('vcpkg', 'bootstrap-vcpkg.bat'), '-disableMetrics'],
                                     cwd=self.path('vcpkg')))
            else:
                steps.append(Command([self.path('vcpkg', 'bootstrap-vcpkg.sh'), '-disableMetrics'],
                                     cwd=self.path('vcpkg')))
        return steps

    def _install(self, manifest_root, install_root, triplet, environment=None):
        return Command([self.vcpkg_tool(), 'install', '--x-manifest-root=' + manifest_root,
                        '--x-install-root=' + install_root, '--triplet=' + triplet],
                       cwd=manifest_root, environment=environment or {})

    def vcpkg(self):
        return self._vcpkg_ready() + [self._install(self.repo, self.path('vcpkg_installed'), self.triplet)]

    def raw(self):
        environment = {}
        if self.platform == 'windows':
            studio = self.host.visual_studio()
            compiler = os.path.join(studio, 'VC', 'Tools', 'Llvm', 'x64', 'bin', 'clang-cl.exe') if studio else None
            if not compiler or not self.host.exists(compiler):
                raise Refused('the private RAW stack is built by Visual Studio\'s clang-cl, and no Visual Studio with '
                              'the C++ Clang tools is installed')
            environment['AN_RAW_CLANG_CL'] = compiler
        else:
            for compiler in RAW_COMPILERS:
                if not self.host.exists(compiler):
                    raise Refused('%s, the compiler the private RAW stack is built by, is not installed; run --system '
                                  'first' % compiler)
        root = self.path('build/vcpkg/raw')
        return self._vcpkg_ready() + [self._install(root, os.path.join(root, 'vcpkg_installed'),
                                                    RAW_TRIPLET[self.platform], environment)]

    def opencl(self):
        if self.platform != 'windows':
            raise Refused('the OpenCL proof backend is made on Windows alone')
        root = self.path('build/vcpkg/opencl')
        return self._vcpkg_ready() + [self._install(root, os.path.join(root, 'vcpkg_installed'), OPENCL_TRIPLET)]

    def qt(self):
        qt = self.versions['qt']
        package = self.path('Qt6', qt['version'], qt['directory'][self.platform], 'lib', 'cmake', 'Qt6',
                            'Qt6Config.cmake')
        if self.host.exists(package):
            return []
        environment = self.path('Qt6', '.aqtinstall')
        interpreter = os.path.join(environment, 'Scripts' if self.platform == 'windows' else 'bin',
                                   'python.exe' if self.platform == 'windows' else 'python')
        host_name, arch = qt['aqt'][self.platform]
        return [Command([sys.executable, '-m', 'venv', environment]),
                Command([interpreter, '-m', 'pip', 'install', 'aqtinstall==' + self.versions['aqtinstall']]),
                Command([interpreter, '-m', 'aqt', 'install-qt', host_name, 'desktop', qt['version'], arch, '-O',
                         self.path('Qt6')])]

    def python_stamp(self):
        return {'python': self.versions['python'], 'pip': self.versions['pip'], 'pyside6': self.versions['pyside6']}

    def python(self):
        target = self.python_target()
        stamp = os.path.join(target, STAMP)
        try:
            if json.loads(pathlib.Path(stamp).read_text(encoding='utf-8')) == self.python_stamp():
                return []
        except (OSError, ValueError):
            pass
        python = self.versions['python']
        url = python['archive'].format(build=python['build'], version=python['version'],
                                       target=python['target'][self.platform])
        expected = python['sha256'][self.platform]
        program = self.python_program()
        install = [program, '-m', 'pip', 'install', '--no-user', '--ignore-installed', '--no-warn-script-location']
        # The whole pinned set in one command, so the resolver reads every pin at once: installed apart, pip, setuptools
        # and wheel would bring the newest of what they need, which the next command's pin then replaces, leaving its
        # record behind.
        packages = [name + '==' + version for name, version in self.versions['pip'].items()]
        pyside = [name + '==' + self.versions['pyside6'] for name in PYSIDE_PACKAGES]
        environment = {} if self.platform == 'windows' else {'CC': 'clang', 'CXX': 'clang++'}

        def unpack():
            with tempfile.TemporaryDirectory(prefix='an-python-') as work:
                archive = os.path.join(work, 'python.tar.gz')
                verified_download(self.host, url, archive, expected)
                shutil.rmtree(target, ignore_errors=True)
                with tarfile.open(archive) as handle:
                    handle.extractall(work, filter='tar')
                shutil.move(os.path.join(work, 'python'), target)
                if self.platform == 'linux':
                    link = os.path.join(target, 'bin', 'python')
                    if not os.path.lexists(link):
                        os.symlink('python3', link)

        steps = [Action('download %s, check its SHA-256 is %s, and unpack it into %s' % (url, expected, target), unpack),
                 Command([program, '-m', 'ensurepip', '--upgrade'], environment=environment),
                 Command(install + packages, environment=environment),
                 Command(install + ['--only-binary=:all:'] + pyside, environment=environment)]
        if self.platform == 'windows':
            major, minor = python['version'].split('.')[:2]
            steps.append(Command([program, '-m', 'compileall', os.path.join(target, 'Lib')]))
            steps.append(Command([sys.executable, self.path('build/scripts/tools/package_python_lib.py'),
                                  os.path.join(target, 'Lib') + os.sep,
                                  self.path('python', 'python%s%s.zip' % (major, minor)), '--exclude', 'site-packages']))
        else:
            steps.append(Command([program, '-m', 'compileall', '-x', r'.*\.tmpl\.py$', '.'], cwd=target))

        def write_stamp():
            pathlib.Path(stamp).write_text(json.dumps(self.python_stamp(), indent=2) + '\n', encoding='utf-8')

        steps.append(Action('write %s, which says what the runtime holds' % stamp, write_stamp))
        return steps

    def tsan_onetbb(self, include_root='/usr/include'):
        if self.platform != 'linux':
            raise Refused('the instrumented oneTBB is the linux-tsan preset\'s, and ThreadSanitizer is a Linux build')
        header = os.path.join(include_root, 'oneapi', 'tbb', 'version.h')
        try:
            text = pathlib.Path(header).read_text(encoding='utf-8', errors='replace')
        except OSError as error:
            raise Refused('no oneTBB headers at %s; run --system first' % header) from error
        fields = dict(re.findall(r'^#define\s+TBB_VERSION_(MAJOR|MINOR|PATCH)\s+(\d+)', text, re.MULTILINE))
        if len(fields) != 3:
            raise Refused('%s declares no TBB_VERSION_MAJOR, MINOR and PATCH' % header)
        version = '%s.%s.%s' % (fields['MAJOR'], fields['MINOR'], fields['PATCH'])
        onetbb = self.versions['onetbb-tsan']
        if version not in onetbb['sha256']:
            raise Refused('the installed oneTBB headers are %s, and build/versions.json pins no digest for it; verify '
                          'the release and add its SHA-256 there' % version)
        url = onetbb['archive'].format(version=version)
        expected = onetbb['sha256'][version]
        output = self.path(TSAN_ONETBB)
        work = os.path.join(tempfile.gettempdir(), 'an-tsan-onetbb-%s' % version)
        source = os.path.join(work, 'oneTBB-%s' % version)
        build = os.path.join(work, 'build')

        def fetch():
            shutil.rmtree(work, ignore_errors=True)
            os.makedirs(work)
            archive = os.path.join(work, 'onetbb.tar.gz')
            verified_download(self.host, url, archive, expected)
            with tarfile.open(archive) as handle:
                handle.extractall(work, filter='tar')

        def install():
            built = sorted(pathlib.Path(build).rglob('libtbb.so.12*'))
            if not built:
                raise Refused('the build produced no libtbb.so.12')
            symbols = self.host.output(['nm', '-D', str(built[0])]) or ''
            if '__tsan' not in symbols:
                raise Refused('%s carries no ThreadSanitizer symbols, so it would not make oneTBB\'s synchronisation '
                              'visible' % built[0])
            os.makedirs(output, exist_ok=True)
            for library in pathlib.Path(built[0]).parent.glob('libtbb.so*'):
                destination = os.path.join(output, library.name)
                if os.path.lexists(destination):
                    os.remove(destination)
                if library.is_symlink():
                    os.symlink(os.readlink(library), destination)
                else:
                    shutil.copy2(library, destination)
            shutil.rmtree(work, ignore_errors=True)

        return [Action('download %s, check its SHA-256 is %s, and unpack it into %s' % (url, expected, work), fetch),
                Command(['cmake', '-S', source, '-B', build, '-DCMAKE_BUILD_TYPE=Release', '-DTBB_TEST=OFF',
                         '-DTBB_EXAMPLES=OFF', '-DTBB_STRICT=OFF', '-DTBB_SANITIZE=thread',
                         '-DCMAKE_C_COMPILER=' + os.environ.get('CC', 'clang'),
                         '-DCMAKE_CXX_COMPILER=' + os.environ.get('CXX', 'clang++')]),
                Command(['cmake', '--build', build, '--parallel', '--target', 'tbb']),
                Action('check the library carries ThreadSanitizer\'s symbols and copy it, with its links, into %s'
                       % output, install)]

    # ---- the tools

    def tool_findings(self):
        """(problems, notes): what is missing or too old, and what was found."""
        problems = []
        notes = []
        studio = self.host.visual_studio() if self.platform == 'windows' else None

        def located(name, *candidates):
            for candidate in candidates:
                if candidate and self.host.exists(candidate):
                    return candidate
            return self.host.which(name)

        bundled = os.path.join(studio, 'Common7', 'IDE', 'CommonExtensions', 'Microsoft', 'CMake') if studio else None
        cmake = located('cmake', os.path.join(bundled, 'CMake', 'bin', 'cmake.exe') if bundled else None)
        minimum = self.versions['cmake']['minimum']
        if not cmake:
            problems.append('CMake is not installed; the build needs %s or later' % minimum)
        else:
            found = re.search(r'cmake version (\S+)', self.host.output([cmake, '--version']) or '')
            if not found or not at_least(found.group(1), minimum):
                problems.append('CMake %s (%s) is older than %s, the minimum the presets declare'
                                % (found.group(1) if found else 'of no version', cmake, minimum))
            else:
                notes.append('CMake %s' % found.group(1))
        ninja = located('ninja', os.path.join(bundled, 'Ninja', 'ninja.exe') if bundled else None)
        if not ninja:
            problems.append('Ninja is not installed; every preset generates for it')
        else:
            notes.append('Ninja %s' % (self.host.output([ninja, '--version']) or '').strip())

        major = self.versions['clang-format']['major']
        if self.platform == 'windows':
            if not studio:
                problems.append('Visual Studio is not installed; it provides the compilers and the linker')
                return problems, notes
            llvm = os.path.join(studio, 'VC', 'Tools', 'Llvm', 'x64', 'bin')
            for tool in ('clang-cl.exe', 'lld-link.exe', 'llvm-lib.exe'):
                if not self.host.exists(os.path.join(llvm, tool)):
                    problems.append('%s is not installed: the clang-cl presets need Visual Studio\'s "C++ Clang tools '
                                    'for Windows"' % tool)
            formatter = os.path.join(llvm, 'clang-format.exe')
            formatter = formatter if self.host.exists(formatter) else None
            compiler, version = self.host.inno_setup()
            installer_minimum = self.versions['innosetup']['minimum']
            if not compiler:
                notes.append('Inno Setup is not installed; the installers need %s or later' % installer_minimum)
            elif version and not at_least(version, installer_minimum):
                problems.append('Inno Setup %s is older than %s, the minimum the installer script needs'
                                % (version, installer_minimum))
            else:
                notes.append('Inno Setup %s' % (version or 'of unknown version'))
        else:
            for compiler in ('clang', 'clang++') + RAW_COMPILERS:
                if not located(compiler, compiler if compiler.startswith('/') else None):
                    problems.append('%s is not installed; run --system' % compiler)
            formatter = located('clang-format-%d' % major)
            for entry, name, file_name, _executable in APPIMAGE_FILES:
                path = self.path('installer', file_name)
                pinned = self.versions[entry]
                found = self.host.sha256(path)
                if found is None:
                    notes.append('%s %s is not installed; --tools downloads it' % (name, pinned['version']))
                elif found != pinned['sha256'].lower():
                    problems.append('%s is not %s %s: its SHA-256 is %s, where build/versions.json pins %s; '
                                    '--tools replaces it' % (path, name, pinned['version'], found, pinned['sha256']))
                else:
                    notes.append('%s %s' % (name, pinned['version']))
        found = re.search(r'clang-format version (\d+)', self.host.output([formatter, '--version']) or '') \
            if formatter else None
        if not found:
            problems.append('clang-format %d is not installed; the formatter is pinned to that major' % major)
        elif int(found.group(1)) != major:
            problems.append('clang-format %s is installed and the formatter is pinned to %d' % (found.group(1), major))
        else:
            notes.append('clang-format %s' % found.group(1))
        return problems, notes

    def tools(self):
        steps = []
        if self.platform == 'linux':
            steps.extend(self._linux_tool_installs())
        steps.append(Action('check the tools: CMake, Ninja, the compilers, clang-format and the packagers',
                            self._check_tools))
        return steps

    def _check_tools(self):
        problems, notes = self.tool_findings()
        for note in notes:
            print('found: ' + note)
        if problems:
            raise Refused('; '.join(problems))

    def _linux_tool_installs(self):
        steps = []
        for name in ('clang-format', 'clang-tidy'):
            major = self.versions[name]['major']
            if self.host.which('%s-%d' % (name, major)):
                continue
            steps.append(Command(['bash', '-c',
                                  'set -euo pipefail; codename="$(. /etc/os-release && echo "$VERSION_CODENAME")"; '
                                  'sudo apt-get install -y ca-certificates curl gnupg; '
                                  'curl -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key '
                                  '| sudo tee /etc/apt/trusted.gpg.d/apt.llvm.org.asc >/dev/null; '
                                  'echo "deb http://apt.llvm.org/${codename}/ llvm-toolchain-${codename}-%d main" '
                                  '| sudo tee /etc/apt/sources.list.d/llvm-toolchain-%d.list >/dev/null; '
                                  'sudo apt-get update -y; sudo apt-get install -y %s-%d' % (major, major, name, major)]))
        doxygen = self.versions['doxygen']
        installed = self.host.which('doxygen')
        found = (self.host.output([installed, '--version']) or '').split() if installed else []
        if not (found and at_least(found[0], doxygen['minimum'])):
            target = '/usr/local/bin/doxygen'

            def install_doxygen():
                with tempfile.TemporaryDirectory(prefix='an-doxygen-') as work:
                    archive = os.path.join(work, 'doxygen.tar.gz')
                    verified_download(self.host, doxygen['url'], archive, doxygen['sha256'])
                    with tarfile.open(archive) as handle:
                        handle.extractall(work, filter='tar')
                    binary = os.path.join(work, 'doxygen-%s' % doxygen['version'], 'bin', 'doxygen')
                    if subprocess.run(['sudo', 'install', '-m', '0755', binary, target], check=False).returncode:
                        raise Refused('%s could not be installed into %s' % (binary, target))

            steps.append(Action('download Doxygen %s from %s, check its SHA-256 is %s, and install it as %s'
                                % (doxygen['version'], doxygen['url'], doxygen['sha256'], target), install_doxygen))
        # What the AppImage is made with is held by its digest, not by being there: a checkout keeps the appimagetool an
        # earlier packager downloaded, the newest of its day, where the pinned one belongs.
        for entry, name, file_name, executable in APPIMAGE_FILES:
            pinned = self.versions[entry]
            destination = self.path('installer', file_name)
            held = self.host.sha256(destination)
            if held == pinned['sha256'].lower():
                continue
            url = pinned['url'].format(version=pinned['version'])

            def install(url=url, destination=destination, digest=pinned['sha256'], executable=executable):
                verified_download(self.host, url, destination, digest)
                if executable:
                    os.chmod(destination, 0o755)

            replaced = 'replace the %s at %s, whose SHA-256 is %s: ' % (name, destination, held) if held else ''
            steps.append(Action(replaced + 'download %s %s from %s, check its SHA-256 is %s, and keep it as %s'
                                % (name, pinned['version'], url, pinned['sha256'], destination), install))
        return steps

    def plan(self, steps):
        """[(step, [Command or Action])] for the steps named, in their order."""
        ordered = [step for step in STEPS if step in steps]
        return [(step, getattr(self, step.replace('-', '_'))()) for step in ordered]


def main(argv=None, host=None, repo_root=REPO_ROOT, stream=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    for step in STEPS:
        parser.add_argument('--' + step, action='store_true', help='the %s step' % step)
    parser.add_argument('--all', action='store_true', help='every step of the default set (the default)')
    parser.add_argument('--dry-run', action='store_true', help='print what each step would run, and run nothing')
    parser.add_argument('--triplet', help='the general triplet the root manifest is installed for')
    parser.add_argument('--versions', default=VERSIONS, help='the versions file, from the repository root')
    arguments = parser.parse_args(argv)
    out = stream if stream is not None else sys.stdout
    host = host or Host()

    chosen = [step for step in STEPS if getattr(arguments, step.replace('-', '_'))]
    if arguments.all or not chosen:
        chosen = sorted(set(chosen) | set(DEFAULT_STEPS[host.platform]), key=STEPS.index)
    try:
        bootstrap = Bootstrap(repo_root, read_versions(repo_root, arguments.versions), host, arguments.triplet)
        plan = bootstrap.plan(chosen)
    except Refused as error:
        print('refused: %s' % error, file=out)
        return 1
    for step, actions in plan:
        print('== %s%s' % (step, '' if actions else ': already there, nothing to do'), file=out, flush=True)
        for action in actions:
            print(action.text(), file=out, flush=True)
            if arguments.dry_run:
                continue
            try:
                if isinstance(action, Command):
                    code = host.run(action)
                    if code != 0:
                        print('failed: %s exited %d' % (action.argv[0], code), file=out)
                        return 1
                else:
                    action.perform()
            except Refused as error:
                print('refused: %s' % error, file=out)
                return 1
    return 0


if __name__ == '__main__':
    sys.exit(main())
