# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
"""Tests for check_dependency_provenance.

Run with:
    python build/scripts/tools/check_dependency_provenance_test.py

Most cases build a throwaway tree with a register of their own, because what is being tested is
whether each rule fires, and a rule that only ever sees a passing repository proves nothing. The
shape of each case is the same: write a register and the tree it claims, break one thing, and say
which sentence comes back.

The last cases read the repository itself, because the register exists to describe this tree and a
checker that agreed with a synthetic one would still be free to disagree with the real one.
"""

from __future__ import annotations

import io
import os
import pathlib
import shutil
import sys
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

import check_dependency_provenance as provenance  # noqa: E402
import cmake_tree_fixture as fixture  # noqa: E402


LIBRARY = """\
library onetbb
    role        The parallelism library.
    kind        packaged
    linkage     shared
    version     2023.1.0
    source      vcpkg port `tbb[hwloc]`
    upstream    https://github.com/uxlfoundation/oneTBB
    license     Apache-2.0
    security    Upstream releases.
    build       vcpkg.json
    deploy      cmake/AfterNightRuntime.cmake copies tbb12.dll beside the binaries that import it
    artifacts   tbb12.dll
    boundary    include group `onetbb`, allowed to the runtime layer only
    targets     AfterNightEngine
    links       none
    reported    compiled=yes loaded=yes
"""

PORTED = """\
ported demosaic-rawtherapee
    role        One demosaic method.
    files       src/AfterNightEngine/src/kernels/reference/DemosaicKernelsFast.cpp
    marker      RawTherapee
    upstream    RawTherapee
    author      Emil Martinec
    license     GPL-3.0-or-later
    relation    adapted
    divergence  Owned here.
    record      docs/dev/guides/DEPENDENCIES.md, and the module comment of each file
"""


class RegisterCase(unittest.TestCase):
    """A throwaway repository holding exactly what one rule needs."""

    def setUp(self):
        self.root = pathlib.Path(tempfile.mkdtemp())
        self.addCleanup(shutil.rmtree, self.root, ignore_errors=True)
        self.write('vcpkg.json', '{"dependencies": [{"name": "tbb", "features": ["hwloc"]}]}\n')
        # The runtime deployment copies every import of the binaries and names none of them.
        self.write('cmake/AfterNightRuntime.cmake', 'function(an_runtime_deployment)\nendfunction()\n')
        self.write('docs/dev/guides/DEPENDENCIES.md', '# Dependencies\n')
        self.write('src/AfterNightEngine/src/kernels/reference/DemosaicKernelsFast.cpp',
                   '// Derived from the fast demosaic of RawTherapee, copyright 2008-2010 Emil Martinec, GPL-3.\n')
        self.write('src/AfterNightEngine/src/runtime/DependencyReport.cpp',
                   'void reportOneTbb(DependencyVersion& entry)\n{\n    entry.name = "onetbb";\n}\n')
        self.write('src/AfterNightTests/Test_EngineCore/DependencyReportTest.cpp',
                   'constexpr std::array<Expectation, 1u> kExpected{{\n    {"onetbb", true, true},\n}};\n')

    def write(self, relative, text):
        path = self.root / relative
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding='utf-8')
        return path

    def register(self, text):
        self.write(provenance.REGISTER, text)

    def findings(self, text=None):
        if text is not None:
            self.register(text)
        records, problems = provenance.parse_register(
            (self.root / provenance.REGISTER).read_text(encoding='utf-8'))
        provenance.check_schema(records, problems)
        if problems:
            return problems
        provenance.check_build_and_deploy(str(self.root), records, problems)
        provenance.check_engine_report(str(self.root), records, problems)
        provenance.check_ported(str(self.root), records, problems)
        return problems


class SchemaCase(RegisterCase):
    """The shape of a record, before anything is compared against the tree."""

    def test_a_complete_register_has_nothing_to_say(self):
        self.assertEqual(self.findings(LIBRARY + '\n' + PORTED), [])

    def test_a_missing_field_is_named(self):
        text = LIBRARY.replace('    license     Apache-2.0\n', '')
        self.assertTrue(any('missing license' in problem for problem in self.findings(text + '\n' + PORTED)))

    def test_an_empty_field_is_the_same_as_a_missing_one(self):
        text = LIBRARY.replace('    license     Apache-2.0\n', '    license     \n')
        self.assertTrue(any('missing license' in problem for problem in self.findings(text + '\n' + PORTED)))

    def test_an_unknown_field_is_refused(self):
        text = LIBRARY + '    notes       something\n'
        self.assertTrue(any('not a field of a library record' in problem
                            for problem in self.findings(text + '\n' + PORTED)))

    def test_a_kind_outside_the_set_is_refused(self):
        text = LIBRARY.replace('    kind        packaged\n', '    kind        borrowed\n')
        self.assertTrue(any("kind 'borrowed' is not one of" in problem
                            for problem in self.findings(text + '\n' + PORTED)))

    def test_a_relation_outside_the_set_is_refused(self):
        text = PORTED.replace('    relation    adapted\n', '    relation    copied\n')
        self.assertTrue(any("relation 'copied' is not one of" in problem
                            for problem in self.findings(LIBRARY + '\n' + text)))

    def test_a_reported_field_that_is_not_the_shape_is_refused(self):
        text = LIBRARY.replace('    reported    compiled=yes loaded=yes\n', '    reported    both\n')
        self.assertTrue(any('is not compiled=' in problem for problem in self.findings(text + '\n' + PORTED)))

    def test_a_record_declared_twice_is_refused(self):
        self.assertTrue(any('declared twice' in problem
                            for problem in self.findings(LIBRARY + '\n' + LIBRARY + '\n' + PORTED)))

    def test_a_field_stated_twice_is_refused(self):
        text = LIBRARY + '    kind        vendored\n'
        self.assertTrue(any('states kind twice' in problem
                            for problem in self.findings(text + '\n' + PORTED)))

    def test_a_carried_port_without_a_marker_is_refused(self):
        text = PORTED.replace('    marker      RawTherapee\n', '    marker      none\n')
        self.assertTrue(any('names the phrase that keeps it' in problem
                            for problem in self.findings(LIBRARY + '\n' + text)))

    def test_a_not_carried_port_with_a_marker_is_refused(self):
        text = PORTED.replace('    relation    adapted\n', '    relation    not-carried\n')
        self.assertTrue(any('has no attribution to keep' in problem
                            for problem in self.findings(LIBRARY + '\n' + text)))

    def test_a_field_value_continues_onto_the_next_line(self):
        text = LIBRARY.replace('    license     Apache-2.0\n', '    license     Apache-2.0\n                and nothing else\n')
        records, problems = provenance.parse_register(text)
        self.assertEqual(problems, [])
        self.assertEqual(records[0].fields['license'], 'Apache-2.0 and nothing else')


class BuildAndDeployCase(RegisterCase):
    """Whether the scripts a record names exist and do what it says they do."""

    def test_a_build_owner_that_does_not_exist_is_named(self):
        text = LIBRARY.replace('    build       vcpkg.json\n', '    build       build/vcpkg/nothing/vcpkg.json\n')
        self.assertTrue(any('which does not exist' in problem
                            for problem in self.findings(text + '\n' + PORTED)))

    def test_a_port_no_named_script_installs_is_named(self):
        text = LIBRARY.replace('`tbb[hwloc]`', '`tbb[nothing]`')
        self.assertTrue(any('installs `tbb[nothing]`' in problem
                            for problem in self.findings(text + '\n' + PORTED)))

    def test_a_packaged_record_that_names_no_port_is_refused(self):
        text = LIBRARY.replace('vcpkg port `tbb[hwloc]`', 'a package manager')
        self.assertTrue(any('names the port it comes from in backticks' in problem
                            for problem in self.findings(text + '\n' + PORTED)))

    def test_an_artifact_a_named_tool_does_not_deploy_is_named(self):
        self.write('build/scripts/tools/deploy_library.py', "shutil.copy2(source / 'tbb12.dll', runnable)\n")
        text = LIBRARY.replace('    deploy      cmake/AfterNightRuntime.cmake copies tbb12.dll beside the binaries that import it\n',
                               '    deploy      build/scripts/tools/deploy_library.py copies tbb12.dll\n')
        self.assertEqual(self.findings(text + '\n' + PORTED), [])
        text = text.replace('    artifacts   tbb12.dll\n', '    artifacts   tbb13.dll\n')
        self.assertTrue(any('deploys tbb13.dll' in problem
                            for problem in self.findings(text + '\n' + PORTED)))

    def test_the_runtime_deployment_deploys_a_shared_library_it_does_not_name(self):
        """It copies whatever the binaries import; that every import is beside them is held on the deployed tree."""
        for artifact in ('tbb13.dll', 'libtbb.so.12', 'library{suffix}.dll', 'python3*.dll'):
            text = LIBRARY.replace('    artifacts   tbb12.dll\n', '    artifacts   %s\n' % artifact)
            self.assertEqual(self.findings(text + '\n' + PORTED), [], artifact)

    def test_the_runtime_deployment_deploys_nothing_but_a_shared_library(self):
        text = LIBRARY.replace('    artifacts   tbb12.dll\n', '    artifacts   tbb12.dll, tbb-data/\n')
        self.assertTrue(any('deploys tbb-data/' in problem
                            for problem in self.findings(text + '\n' + PORTED)))

    def test_nothing_deployed_needs_no_deploy_owner(self):
        text = LIBRARY.replace('    artifacts   tbb12.dll\n', '    artifacts   none\n')
        text = text.replace('    deploy      cmake/AfterNightRuntime.cmake copies tbb12.dll beside the binaries that import it\n',
                            '    deploy      nothing to deploy: header-only\n')
        self.assertEqual(self.findings(text + '\n' + PORTED), [])

    def test_a_glob_is_matched_the_way_the_tool_writes_it(self):
        self.write('build/scripts/tools/deploy_library.py', "for path in root.glob('share/tbb/*.pak'):\n    copy(path)\n")
        text = LIBRARY.replace('    deploy      cmake/AfterNightRuntime.cmake copies tbb12.dll beside the binaries that import it\n',
                               '    deploy      build/scripts/tools/deploy_library.py and cmake/AfterNightRuntime.cmake\n')
        text = text.replace('    artifacts   tbb12.dll\n', '    artifacts   tbb12.dll, share/tbb/*.pak\n')
        self.assertEqual(self.findings(text + '\n' + PORTED), [])


COMMIT = 'ceca3adcfc06b66face78dd22a1422cc3ccd85cd'


class FetchedCase(RegisterCase):
    """A library fetched from its upstream's published release and built by the build of this repository."""

    PORTFILE = 'build/vcpkg/overlay-ports/library/portfile.cmake'
    MODULE = 'cmake/FetchLibrary.cmake'

    def setUp(self):
        super().setUp()
        self.write(self.PORTFILE, self.portfile('example/library', 'v1.1.0', COMMIT))
        self.write(self.MODULE, self.module('example/library', 'v1.1.0', COMMIT))

    @staticmethod
    def portfile(repository, tag, commit):
        return 'vcpkg_from_github(\n    REPO %s\n    REF %s # the tag %s\n)\n' % (repository, commit, tag)

    @staticmethod
    def module(repository, tag, commit):
        return ('FetchContent_Declare(library GIT_REPOSITORY https://github.com/%s.git GIT_TAG %s) # %s\n'
                % (repository, commit, tag))

    def record(self, source=None, build=None):
        return ('library library\n'
                '    role        A library.\n'
                '    kind        fetched\n'
                '    linkage     shared\n'
                '    version     1.1.0\n'
                '    source      ' + (source or 'release `example/library@v1.1.0`, commit ' + COMMIT) + '\n'
                '    upstream    https://github.com/example/library\n'
                '    license     Apache-2.0\n'
                '    security    Upstream releases.\n'
                '    build       ' + (build or self.PORTFILE + ', ' + self.MODULE) + '\n'
                '    deploy      cmake/AfterNightRuntime.cmake\n'
                '    artifacts   library-1.1.dll\n'
                '    boundary    none\n'
                '    targets     AfterNightEngine\n'
                '    links       none\n')

    def test_a_release_every_build_owner_names_has_nothing_to_say(self):
        self.assertEqual(self.findings(LIBRARY + '\n' + self.record() + '\n' + PORTED), [])

    def test_a_fetched_record_names_its_release_and_its_commit(self):
        for source in ('release `example/library` at its latest tag', 'release `example/library@v1.1.0`'):
            problems = self.findings(LIBRARY + '\n' + self.record(source=source) + '\n' + PORTED)
            self.assertTrue(any('names the release it is fetched from' in problem for problem in problems),
                            (source, problems))

    def test_a_build_owner_that_fetches_another_release_is_named(self):
        self.write(self.MODULE, self.module('example/library', 'v1.0.1', COMMIT))
        problems = self.findings(LIBRARY + '\n' + self.record() + '\n' + PORTED)
        self.assertTrue(any('FetchLibrary.cmake does not fetch v1.1.0' in problem for problem in problems), problems)

    def test_a_build_owner_that_pins_another_commit_is_named(self):
        self.write(self.PORTFILE, self.portfile('example/library', 'v1.1.0', '0' * 40))
        problems = self.findings(LIBRARY + '\n' + self.record() + '\n' + PORTED)
        self.assertTrue(any('portfile.cmake does not pin %s' % COMMIT in problem for problem in problems),
                        problems)

    def test_a_build_owner_that_fetches_another_repository_is_named(self):
        self.write(self.MODULE, self.module('other/library', 'v1.1.0', COMMIT))
        problems = self.findings(LIBRARY + '\n' + self.record() + '\n' + PORTED)
        self.assertTrue(any('FetchLibrary.cmake does not fetch example/library' in problem for problem in problems),
                        problems)


class EngineReportCase(RegisterCase):
    """Whether the register, the engine's report and the suite agree."""

    def test_a_library_the_engine_reports_and_the_register_does_not_is_named(self):
        self.write('src/AfterNightEngine/src/runtime/DependencyReport.cpp',
                   'entry.name = "onetbb";\nentry.name = "libtiff";\n')
        self.assertTrue(any('the engine reports libtiff' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))

    def test_a_library_the_register_reports_and_the_engine_does_not_is_named(self):
        self.write('src/AfterNightEngine/src/runtime/DependencyReport.cpp', '\n')
        self.assertTrue(any('the engine reports no such dependency' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))

    def test_a_shape_the_suite_pins_differently_is_named(self):
        self.write('src/AfterNightTests/Test_EngineCore/DependencyReportTest.cpp',
                   '{"onetbb", true, false},\n')
        self.assertTrue(any('is pinned as compiled=yes loaded=no' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))

    def test_a_library_the_suite_pins_and_the_register_does_not_is_named(self):
        self.write('src/AfterNightTests/Test_EngineCore/DependencyReportTest.cpp',
                   '{"onetbb", true, true},\n{"libtiff", true, true},\n')
        self.assertTrue(any('the suite pins libtiff' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))

    def test_a_missing_suite_is_a_finding_rather_than_a_pass(self):
        (self.root / 'src/AfterNightTests/Test_EngineCore/DependencyReportTest.cpp').unlink()
        self.assertTrue(any('the suite that pins the report does not exist' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))


class PortedCase(RegisterCase):
    """Whether a ported subsystem's files still say where they came from."""

    def test_a_file_that_lost_its_attribution_is_named(self):
        self.write('src/AfterNightEngine/src/kernels/reference/DemosaicKernelsFast.cpp',
                   '// The gradient-weighted estimate.\n')
        self.assertTrue(any('no longer contains' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))

    def test_a_file_a_record_names_and_the_tree_does_not_have_is_named(self):
        (self.root / 'src/AfterNightEngine/src/kernels/reference/DemosaicKernelsFast.cpp').unlink()
        self.assertTrue(any('which does not exist' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))

    def test_a_document_that_does_not_exist_is_named(self):
        (self.root / 'docs/dev/guides/DEPENDENCIES.md').unlink()
        self.assertTrue(any('record names docs/dev/guides/DEPENDENCIES.md, which does not exist' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))

    def test_a_record_that_names_no_document_is_named(self):
        text = PORTED.replace('docs/dev/guides/DEPENDENCIES.md, and the module comment of each file',
                              'the module comment of each file')
        self.assertTrue(any('record names no document of this tree' in problem
                            for problem in self.findings(LIBRARY + '\n' + text)))

    def test_the_documents_a_record_names_are_read_out_of_its_sentence(self):
        self.assertEqual(provenance.record_documents('docs/dev/guides/DEPENDENCIES.md, and the module comment'),
                         ['docs/dev/guides/DEPENDENCIES.md'])
        self.assertEqual(provenance.record_documents('docs/dev/guides/DEPENDENCIES.md and docs/dev/A_PROVENANCE.md.'),
                         ['docs/dev/guides/DEPENDENCIES.md', 'docs/dev/A_PROVENANCE.md'])
        self.assertEqual(provenance.record_documents('the module comment of the file'), [])

    def test_a_new_file_carrying_an_attribution_and_no_record_is_named(self):
        self.write('src/AfterNightEngine/src/kernels/reference/DemosaicKernelsOther.cpp',
                   '// Derived from somebody, copyright 2011 Someone, GPL-3.\n')
        self.assertTrue(any('and no ported record claims it' in problem
                            for problem in self.findings(LIBRARY + '\n' + PORTED)))

    def test_prose_about_a_copyright_is_not_an_attribution(self):
        # The narrowing this rule needs to be usable: the engine's own comments describe a library's
        # copyright banner without carrying one, and a sweep that reported those would report
        # sentences rather than obligations.
        self.write('src/AfterNightEngine/src/io/tiff/TiffCodec.cpp',
                   '// libtiff answers with a multi-line copyright banner and the version is read out of it.\n')
        self.assertEqual(self.findings(LIBRARY + '\n' + PORTED), [])


class LinkSpellingCase(unittest.TestCase):
    """How a Debug link name is reduced to the library it is a build of."""

    def test_a_trailing_d_is_a_debug_spelling(self):
        self.assertIn('gsl', list(provenance.link_spellings('gsld')))

    def test_a_debug_suffix_is_a_debug_spelling(self):
        self.assertIn('tbb12', list(provenance.link_spellings('tbb12_debug')))

    def test_the_token_itself_comes_first(self):
        self.assertEqual(list(provenance.link_spellings('tiff'))[0], 'tiff')

    def test_a_conditional_link_is_returned_as_conditional(self):
        records, problems = provenance.parse_register(
            LIBRARY.replace('    links       none\n',
                            '    links       afternight_rawspeed (AFTERNIGHT_RAWSPEED)\n'))
        self.assertEqual(problems, [])
        claimed, conditional = provenance.registered_links(records)
        self.assertIn('afternight_rawspeed', claimed)
        self.assertIn('afternight_rawspeed', conditional)


class ConfiguredTreeCase(RegisterCase):
    """What the link rules do when there is no current configured tree to read."""

    def test_a_root_with_no_configured_tree_says_so_rather_than_passing(self):
        self.register(LIBRARY + '\n' + PORTED)
        problems = []
        provenance.check_links(str(self.root), provenance.parse_register(
            (self.root / provenance.REGISTER).read_text(encoding='utf-8'))[0], problems, out=io.StringIO())
        self.assertTrue(any('no current configured tree' in problem for problem in problems), problems)

    def test_this_repository_has_at_least_one_current_tree(self):
        usable, _ = provenance.usable_trees(provenance.REPO_ROOT)
        self.assertTrue(usable, 'configure a preset before running this suite')

    def test_a_tree_that_is_missing_or_stale_is_named_rather_than_ignored(self):
        report = io.StringIO()
        problems = []
        records, _ = provenance.parse_register(
            (pathlib.Path(provenance.REPO_ROOT) / provenance.REGISTER).read_text(encoding='utf-8'))
        provenance.check_links(str(provenance.REPO_ROOT), records, problems, out=report)
        _, _, unusable = provenance.engine_link_tokens(provenance.REPO_ROOT)
        if unusable:
            self.assertIn('not checking for links no target carries', report.getvalue())
        else:
            self.assertEqual(report.getvalue(), '')


class InstalledCase(RegisterCase):
    """The package databases the manifests were installed into are compared with the ports declared for their own
    platform."""

    def setUp(self):
        super().setUp()
        self.manifest('{"name": "tbb", "features": ["hwloc"]}')

    def manifest(self, *entries):
        self.write('vcpkg.json', '{"dependencies": [%s]}\n' % ', '.join(entries))

    def status(self, package='sentinel', version='1.0', architecture='x64-linux'):
        self.write('vcpkg_installed/vcpkg/status',
                   'Package: %s\nVersion: %s\nArchitecture: %s\n'
                   % (package, version, architecture))

    def installed_findings(self, text):
        records, problems = provenance.parse_register(text)
        self.assertEqual(problems, [])
        provenance.check_installed(records, provenance.install_roots(str(self.root)), problems,
                                   repo_root=str(self.root))
        return problems

    def test_a_windows_only_port_is_not_required_by_a_linux_database(self):
        self.manifest('{"name": "tbb", "features": ["hwloc"], "platform": "windows"}')
        self.status()
        self.assertEqual(self.installed_findings(LIBRARY), [])

    def test_a_port_no_manifest_declares_is_not_required(self):
        self.manifest('"zlib"')
        self.status()
        self.assertEqual(self.installed_findings(LIBRARY), [])

    def test_a_port_the_manifest_declares_must_be_present(self):
        self.status()
        self.assertTrue(any('`tbb` is not installed' in problem
                            for problem in self.installed_findings(LIBRARY)))

    def test_the_other_manifests_trees_are_read_as_well(self):
        self.status()
        self.write('build/vcpkg/raw/vcpkg.json', '{"dependencies": ["afternight-libraw"]}\n')
        self.write('build/vcpkg/raw/vcpkg_installed/vcpkg/status',
                   'Package: tbb\nVersion: 2023.1.0\nArchitecture: x64-linux-raw\n')
        self.assertEqual(self.installed_findings(LIBRARY), [])

    def test_no_installed_tree_is_a_finding(self):
        self.assertTrue(any('no package database to compare against' in problem
                            for problem in self.installed_findings(LIBRARY)))

    def test_a_port_at_the_recorded_version_passes(self):
        self.status(package='tbb', version='2023.1.0')
        self.assertEqual(self.installed_findings(LIBRARY), [])

    def test_a_port_at_another_version_is_named(self):
        self.status(package='tbb', version='2022.0.0')
        self.assertTrue(any('installed at 2022.0.0' in problem
                            for problem in self.installed_findings(LIBRARY)))


OUTSIDE = """\
outside libsodium
    reason      Only the product signs with it; no target of the engine links it.
"""


class ManifestCase(RegisterCase):
    """The manifests the build installs its ports from and the register name the same ports and feature sets."""

    def setUp(self):
        super().setUp()
        self.manifest('{"name": "tbb", "features": ["hwloc"]}', '"libsodium"')

    def manifest(self, *entries, relative='vcpkg.json'):
        self.write(relative, '{"dependencies": [%s]}\n' % ', '.join(entries))

    def manifest_findings(self, text):
        records, problems = provenance.parse_register(text)
        provenance.check_schema(records, problems)
        self.assertEqual(problems, [])
        provenance.check_manifests(str(self.root), records, problems)
        return problems

    def test_a_manifest_the_register_describes_has_nothing_to_say(self):
        self.assertEqual(self.manifest_findings(LIBRARY + '\n' + OUTSIDE), [])

    def test_a_port_named_in_a_manifest_and_not_in_the_register_is_named(self):
        problems = self.manifest_findings(LIBRARY)
        self.assertTrue(any('vcpkg.json names the port `libsodium`, and no record of the register names it' in problem
                            for problem in problems), problems)

    def test_a_port_the_register_names_and_no_manifest_declares_is_named(self):
        self.manifest('"libsodium"')
        problems = self.manifest_findings(LIBRARY + '\n' + OUTSIDE)
        self.assertTrue(any('onetbb names the port `tbb`, which no manifest declares' in problem
                            for problem in problems), problems)

    def test_a_feature_declared_and_not_in_the_register_is_named(self):
        self.manifest('{"name": "tbb", "features": ["hwloc", "extra"]}', '"libsodium"')
        problems = self.manifest_findings(LIBRARY + '\n' + OUTSIDE)
        self.assertTrue(any('vcpkg.json asks for `tbb[extra,hwloc]`, and no record of the register names that feature '
                            'set' in problem for problem in problems), problems)

    def test_a_port_without_its_defaults_is_written_with_core(self):
        self.manifest('{"name": "tbb", "features": ["hwloc"]}',
                      '{"name": "tbb", "default-features": false, "features": ["hwloc"], "platform": "linux"}',
                      '"libsodium"')
        problems = self.manifest_findings(LIBRARY + '\n' + OUTSIDE)
        self.assertTrue(any('asks for `tbb[core,hwloc]` on linux' in problem for problem in problems), problems)
        both = LIBRARY.replace('vcpkg port `tbb[hwloc]`', 'vcpkg port `tbb[hwloc]`, `tbb[core,hwloc]` on Linux')
        self.assertEqual(self.manifest_findings(both + '\n' + OUTSIDE), [])

    def test_the_other_manifests_are_read_as_well(self):
        self.manifest('"libsodium"')
        self.manifest('{"name": "tbb", "features": ["hwloc"]}', relative='build/vcpkg/raw/vcpkg.json')
        self.assertEqual(self.manifest_findings(LIBRARY + '\n' + OUTSIDE), [])

    def test_a_port_both_recorded_and_outside_is_named(self):
        problems = self.manifest_findings(LIBRARY + '\n' + OUTSIDE.replace('libsodium', 'tbb'))
        self.assertTrue(any('`tbb` is both recorded and declared outside the register' in problem
                            for problem in problems), problems)

    def test_an_outside_record_no_manifest_declares_is_named(self):
        problems = self.manifest_findings(LIBRARY + '\n' + OUTSIDE + '\n' + OUTSIDE.replace('libsodium', 'gone'))
        self.assertTrue(any('outside gone: no manifest declares that port' in problem for problem in problems),
                        problems)

    def test_an_outside_record_states_its_reason(self):
        records, problems = provenance.parse_register('outside libsodium\n    role        x\n')
        provenance.check_schema(records, problems)
        self.assertTrue(any('missing reason' in problem for problem in problems), problems)

    def test_a_manifest_is_a_build_owner_that_installs_the_ports_it_declares(self):
        text = LIBRARY
        self.assertEqual(self.findings(text + '\n' + PORTED + '\n' + OUTSIDE), [])
        self.manifest('{"name": "tbb"}', '"libsodium"')
        self.assertTrue(any('no script it names installs `tbb[hwloc]`' in problem
                            for problem in self.findings(text + '\n' + PORTED + '\n' + OUTSIDE)))

    def test_a_port_s_portfile_pins_the_release_its_record_names(self):
        self.write('build/vcpkg/overlay-ports/library/portfile.cmake',
                   'vcpkg_from_github(\n    REPO example/library\n    REF %s # the tag v1.1.0\n)\n' % COMMIT)
        self.manifest('{"name": "tbb", "features": ["hwloc"]}', '"libsodium"', '"library"')
        record = ('library library\n    role        A library.\n    kind        packaged\n    linkage     shared\n'
                  '    version     1.1.0\n'
                  '    source      overlay port `library`, the release `example/library@v1.1.0`, commit %s\n'
                  '    upstream    https://github.com/example/library\n    license     Apache-2.0\n'
                  '    security    Upstream releases.\n'
                  '    build       vcpkg.json and build/vcpkg/overlay-ports/library/portfile.cmake\n'
                  '    deploy      nothing to deploy\n    artifacts   none\n    boundary    none\n'
                  '    targets     AfterNightEngine\n    links       none\n' % COMMIT)
        self.assertEqual(self.findings(LIBRARY + '\n' + record + '\n' + PORTED), [])
        self.write('build/vcpkg/overlay-ports/library/portfile.cmake',
                   'vcpkg_from_github(\n    REPO example/library\n    REF %s # the tag v1.1.0\n)\n' % ('0' * 40))
        self.assertTrue(any('portfile.cmake does not pin %s' % COMMIT in problem
                            for problem in self.findings(LIBRARY + '\n' + record + '\n' + PORTED)))


class ToolCase(RegisterCase):
    """The tool that installs the ports is the release the vcpkg checkout names, not one kept from an earlier one."""

    def setUp(self):
        super().setUp()
        self.vcpkg = self.root / 'vcpkg'
        self.write('vcpkg/scripts/vcpkg-tool-metadata.txt',
                   'VCPKG_TOOL_RELEASE_TAG=2026-09-26\nVCPKG_GLIBC_SHA=0123abcd\n')

    def tool_findings(self, version_text):
        problems = []
        provenance.check_tool(str(self.vcpkg), problems, version_text=version_text)
        return problems

    def test_the_release_the_checkout_names_passes(self):
        self.assertEqual(self.tool_findings(
            'vcpkg package management program version 2026-09-26-1fd7f1fd6fd3ab3b42e4a8b02b5dd3ea12c50f97\n'), [])

    def test_a_tool_kept_from_an_earlier_checkout_is_named(self):
        problems = self.tool_findings(
            'vcpkg package management program version 2026-07-27-98d7cb0cf1f4686a3e43aa5672b6230c1d56bce8\n')
        self.assertEqual(len(problems), 1)
        self.assertIn('2026-07-27', problems[0])
        self.assertIn('2026-09-26', problems[0])

    def test_a_root_with_no_tool_says_so_rather_than_passing(self):
        problems = self.tool_findings(None)
        self.assertEqual(len(problems), 1)
        self.assertIn('no bootstrapped vcpkg tool', problems[0])

    def test_output_that_names_no_version_is_a_finding(self):
        self.assertEqual(len(self.tool_findings('vcpkg: command failed\n')), 1)

    def test_a_checkout_that_names_no_tool_release_is_a_finding(self):
        self.write('vcpkg/scripts/vcpkg-tool-metadata.txt', 'VCPKG_GLIBC_SHA=0123abcd\n')
        self.assertEqual(len(self.tool_findings(
            'vcpkg package management program version 2026-09-26-1fd7f1fd\n')), 1)


def archive_patterns():
    """The archive set's patterns as `check_public_hygiene.py` reads them, or none where that check is absent - the
    public tree carries neither the check nor its manifest."""
    try:
        import check_public_hygiene as hygiene  # noqa: E402
    except ImportError:
        return []
    path = pathlib.Path(provenance.REPO_ROOT) / hygiene.MANIFEST
    if not path.is_file():
        return []
    entries, _ = hygiene.parse_manifest(path.read_text(encoding='utf-8'))
    return [hygiene.pattern_regex(entry.pattern) for entry in entries if entry.klass != hygiene.MOVE]


class RepositoryCase(unittest.TestCase):
    """The real register against the real tree."""

    def setUp(self):
        self.records, problems = provenance.parse_register(
            (pathlib.Path(provenance.REPO_ROOT) / provenance.REGISTER).read_text(encoding='utf-8'))
        self.assertEqual(problems, [])

    def test_the_register_and_the_tree_agree(self):
        self.assertEqual(provenance.check(str(provenance.REPO_ROOT), out=io.StringIO()), [])

    def test_every_library_this_engine_reports_carries_its_shape(self):
        reported = {record.name for record in provenance.libraries(self.records) if 'reported' in record.fields}
        self.assertEqual(reported, set(provenance.engine_reported_names(provenance.REPO_ROOT)))

    def test_every_external_library_group_the_layer_checker_declares_is_decided(self):
        # A group is either a library somebody registered, a group this checker names as belonging to
        # no library, or a group nothing reaches. A fourth answer would be a library with no record.
        import check_include_layers as layers  # noqa: E402
        claimed = provenance.registered_groups(self.records)
        reached = provenance.reached_groups(provenance.REPO_ROOT)
        for group in layers.EXTERNAL_LIBRARIES:
            decided = (group in claimed or group in provenance.NON_LIBRARY_GROUPS or group not in reached)
            self.assertTrue(decided, group)

    def test_every_ported_record_names_a_document_of_the_public_tree_that_exists(self):
        # A document the archive set takes out of the tree is not one a reader of the register can open.
        archived = archive_patterns()
        for record in provenance.ported(self.records):
            documents = provenance.record_documents(record.fields['record'])
            self.assertTrue(documents, record.name)
            for relative in documents:
                self.assertTrue((pathlib.Path(provenance.REPO_ROOT) / relative).is_file(), relative)
                self.assertFalse(any(pattern.match(relative) for pattern in archived), relative)

    def test_the_records_that_carry_upstream_code_are_the_ones_that_say_so(self):
        # The field a licence question is answered from, stated as a property of the register rather
        # than as a consequence of whichever rows happen to be in it: these eighteen carry upstream code,
        # and every other record re-derives a method, replaces one or carries nothing.
        carried = {record.name for record in provenance.ported(self.records)
                   if record.fields['relation'] == 'adapted'}
        self.assertEqual(carried, {'demosaic-rawtherapee', 'nl-bayes-patch-estimator', 'median-networks',
                                   'drizzle-corner-interpolation', 'siril-auto-gradient-removal',
                                   'cosmic-photons-nbcolormapper', 'setiastro-narrowband-palettes',
                                   'deepskystacker-weighted-mean', 'deepskystacker-star-mask',
                                   'siril-star-detection', 'siril-background-sampling',
                                   'pjsr-dark-structure-enhance', 'siril-generalized-hyperbolic-stretch',
                                   'cosmic-photons-generalised-hyperbolic-stretch', 'siril-scnr',
                                   'cosmic-photons-star-reduction', 'siril-color-calibration-background',
                                   'setiastro-statistical-stretch'})


class LicenceHeaderCase(RegisterCase):
    """Every file carries the program's own licence header, which is not a third party's attribution."""

    HEADER = '// SPDX-License-Identifier: GPL-3.0-or-later\n// SPDX-FileCopyrightText: 2026 Ezequiel Ruiz\n\n'

    def test_the_licence_header_is_not_a_third_party_attribution(self):
        self.write('src/AfterNightEngine/src/io/tiff/TiffCodec.cpp', self.HEADER + '// Reads TIFF.\nint a;\n')
        self.assertEqual(self.findings(LIBRARY + '\n' + PORTED), [])

    def test_a_header_stating_another_licence_or_holder_is_still_read(self):
        for header in ('// SPDX-License-Identifier: GPL-3.0-or-later AND BSD-3-Clause\n',
                       '// SPDX-FileCopyrightText: 2011 Someone Else\n'):
            self.write('src/AfterNightEngine/src/io/tiff/TiffCodec.cpp', header + 'int a;\n')
            self.assertTrue(any('and no ported record claims it' in problem
                                for problem in self.findings(LIBRARY + '\n' + PORTED)), header)


class CMakeTreeCase(unittest.TestCase):
    """A configured tree is read for the links its engine targets carry."""

    def setUp(self):
        self.root = tempfile.mkdtemp(prefix='an-provenance-cmake-')
        self.addCleanup(shutil.rmtree, self.root, True)
        self.build = fixture.materialize(self.root)

    def test_a_current_cmake_tree_is_read(self):
        usable, unusable = provenance.usable_trees(self.root)
        self.assertEqual([label for label, _workspaces in usable], ['cmake/fixture'])
        self.assertNotIn('cmake/fixture', ' '.join(unusable))

    def test_the_engine_targets_of_a_cmake_tree_carry_their_links(self):
        tokens, problems, _unusable = provenance.engine_link_tokens(self.root)
        self.assertEqual(problems, [])
        self.assertEqual(tokens.get('tbb12'), {'AfterNightEngine'})
        self.assertIn('Test_EngineCore', tokens.get('enginebenchcommon', set()))

    def test_a_stale_cmake_tree_is_named_rather_than_read(self):
        later = os.path.getmtime(fixture.cmake_tree_index(self.build)) + 60
        os.utime(os.path.join(self.root, 'CMakeLists.txt'), (later, later))
        usable, unusable = provenance.usable_trees(self.root)
        self.assertEqual(usable, [])
        self.assertIn('build/cmake/fixture (stale)', [entry.replace('\\', '/') for entry in unusable])

    def test_a_platform_no_tree_was_configured_for_is_named_and_the_reverse_rule_waits_for_it(self):
        """A link line is per platform: a host holding the trees of one cannot tell a record of the other's links from
        a record nobody removed, so the rule that every claimed link is carried says it did not run."""
        _tokens, _problems, unusable = provenance.engine_link_tokens(self.root)
        read = {workspace.platform for _label, workspaces in provenance.usable_trees(self.root)[0]
                for workspace in workspaces}
        self.assertEqual(len(read), 1)
        missing = [platform for platform in provenance.PLATFORMS if platform not in read]
        self.assertEqual(['no configured tree of %s' % platform for platform in missing],
                         [entry for entry in unusable if entry.startswith('no configured tree of')])
        records, _ = provenance.parse_register(LIBRARY.replace('    links       none\n', '    links       tbb12, tbb\n'))
        problems = []
        report = io.StringIO()
        provenance.check_links(self.root, records, problems, out=report)
        self.assertIn('not checking for links no target carries: no configured tree of %s' % missing[0],
                      report.getvalue())
        self.assertFalse(any('claims the link tbb,' in problem for problem in problems), problems)


if __name__ == '__main__':
    unittest.main(verbosity=2)
