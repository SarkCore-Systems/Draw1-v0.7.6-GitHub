# Draw1 v0.7.0 Open-Source Transition Assessment

## Owner decision

Karl J. Fox confirms that he is both the author and the rights holder operating as SarkCore Systems, and authorizes making the Draw1 v0.7.0 source available under a no-charge, no-resale community licence.

The owner’s later clarification is that artists may sell original artwork they create using Draw1, but nobody may sell Draw1 software, modified Draw1 software, or paid access to its functionality.

## Chosen distribution model

This pack uses the custom Draw1 Free Community and No-Resale Licence v1.0. It permits free use, study, modification, builds, sharing, and contributions. It forbids charging for the software or modified builds. Anyone distributing a compiled copy must provide its complete corresponding source, including the original Draw1 source and modifications, at no charge. It expressly permits artists to sell their own artwork.

This is **source-available, not OSI Open Source**. OSI’s Open Source Definition requires free redistribution, including sale. A licence that prohibits selling copies does not meet that definition. See the official [Open Source Definition](https://opensource.org/osd) and [OSI FAQ](https://opensource.org/faq).

## Project and repository status

- Product version: Draw1 v0.7.0; the VERSION file remains unchanged.
- Pack location: Draw1 Open-Source/Draw1-v0.7.0-Community-Source-Pack.
- Source provenance: the original work folder has no Git metadata, remote, commit history, or tags. This pack is a prepared source snapshot, not a reconstructed Git history.
- Version-label issue: the donor work folder name says v0.8.0 while its VERSION file says 0.7.0. The new pack uses the recorded product version 0.7.0 and does not claim a v0.8.0 release.
- Original donor folder: unchanged.

## Licence and contribution terms

The root LICENSE applies to Draw1-authored code, documentation, and assets. It allows recipients to use, modify, build, and share copies without charge, and forbids charging for Draw1 or modified Draw1 software. Contributors retain copyright and grant the project permission to use, modify, and distribute their contributions under the same terms.

The licence explicitly allows artists to sell original artwork created with Draw1. Third-party components remain governed by their own licences. The pack’s custom terms are not a standard OSI-approved licence; qualified New Zealand legal review is recommended before public release.

## Dependencies and packaging

The source contains Qt 6.12 build configuration, vendored zlib and minizip-ng, Windows installer scripts, and Windows/macOS GitHub Actions jobs. THIRD-PARTY-NOTICES.md remains separate from the Draw1 licence.

Before creating public binary releases, verify exact Qt frameworks, plugins, source availability and relinking requirements for every shipped Windows and macOS artifact. The source tree includes nested PPMd/unRAR material in minizip-ng even though the project manifest says optional codecs are disabled; review whether those unused files should remain in a published source archive.

## Windows and macOS

Windows build and test instructions are in docs/BUILD.md and docs/TESTING.md. The source includes Windows packaging workflows.

The macOS instructions are in docs/MACOS-BUILD.md. The workflow file configures a macos-14 runner with Qt 6.12.0 clang_64 and produces an unsigned DMG. This pack has not been verified by a successful GitHub Actions run or a physical Mac build/launch. Signing, notarisation, Apple Silicon/Intel runtime, save/open, pen devices, accessibility, and display layouts remain unverified.

## Remaining release work

1. Obtain qualified New Zealand legal review of the custom no-resale licence and contribution grant.
2. Review the third-party source tree and Qt/package obligations against actual artifacts.
3. Windows build and tests are complete: all 10 CTest suites passed. See docs/BUILD-VERIFICATION-v0.7.0.md.
4. Run the GitHub Actions workflow after repository setup.
5. Build and test on physical supported Macs; keep unsigned and unnotarised status clear.
6. Create the public GitHub repository only after completing the legal and packaging review.

The clean Windows pack was configured, built, and passed 10/10 CTest suites on Qt 6.12.0/MSVC 2022; see docs/BUILD-VERIFICATION-v0.7.0.md. GitHub Actions and native macOS runtime were not verified.



