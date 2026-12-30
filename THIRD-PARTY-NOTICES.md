# Third-party notices

Draw1-authored code and original materials are covered by the custom Draw1 Free Community and No-Resale Licence v1.0 in LICENSE. Draw1 is source-available, not OSI Open Source. Third-party components below remain under their own licences.

## Qt 6 (Qt Core, Qt GUI, Qt QML, Qt Quick, Qt Quick Controls, Qt Quick Dialogs)

- Copyright (C) The Qt Company Ltd. and other contributors.
- Used under the **GNU Lesser General Public License version 3 (LGPL v3)**.
- Licence text: https://www.gnu.org/licenses/lgpl-3.0.html
- Qt source code: https://download.qt.io/archive/qt/ and https://code.qt.io/

Qt itself bundles further components (for example FreeType, HarfBuzz, libpng, libjpeg,
zlib, PCRE2). Their licences are listed in the Qt documentation under
"Licenses Used in Qt": https://doc.qt.io/qt-6/licenses-used-in-qt.html

## Bundled zlib 1.3.2 and minizip-ng 4.2.2

- zlib: Copyright (C) 1995-2026 Jean-loup Gailly and Mark Adler.
- minizip-ng: Copyright (C) Nathan Moinvaziri; it includes earlier minizip work by
  Mathias Svensson and Gilles Vollant.
- zlib and minizip-ng core files use the zlib licence. Their notices are included below. The nested minizip-ng PPMd/7-Zip subtree has separate terms listed in the nested source section.

Copyright notice:

 (C) 1995-2026 Jean-loup Gailly and Mark Adler

  This software is provided 'as-is', without any express or implied
  warranty.  In no event will the authors be held liable for any damages
  arising from the use of this software.

  Permission is granted to anyone to use this software for any purpose,
  including commercial applications, and to alter it and redistribute it
  freely, subject to the following restrictions:

  1. The origin of this software must not be misrepresented; you must not
     claim that you wrote the original software. If you use this software
     in a product, an acknowledgment in the product documentation would be
     appreciated but is not required.
  2. Altered source versions must be plainly marked as such, and must not be
     misrepresented as being the original software.
  3. This notice may not be removed or altered from any source distribution.

minizip-ng licence notice:

Condition of use and distribution are the same as zlib:

This software is provided 'as-is', without any express or implied
warranty.  In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgement in the product documentation would be
   appreciated but is not required.
2. Altered source versions must be plainly marked as such, and must not be
   misrepresented as being the original software.
3. This notice may not be removed or altered from any source distribution.

No Draw1 source file is copied from Krita, MyPaint, GIMP or any other painting program.


## Nested minizip-ng PPMd / 7-Zip source

The vendored minizip-ng tree contains third-party files under third_party/minizip-ng-4.2.2/third_party/ppmd. Its included notices identify LGPL terms, BSD-2-Clause, BSD-3-Clause, and an unRAR restriction. The project CMake configuration disables MZ_PPMD, and the clean Windows test build did not compile PPMd. These source files are nevertheless present in this source pack and retain their own terms. Verify their need, exact distribution scope, and required notices before public distribution. Do not describe the whole vendored subtree as zlib-only.
## NSIS (Windows installer only)

The setup program is made with NSIS (Nullsoft Scriptable Install System), zlib/libpng
licence. https://nsis.sourceforge.io  - NSIS is not part of Draw1 itself.

## Third-party Qt obligations and Draw1 distribution

This inventory is not legal clearance. Qt components remain under their own LGPL/GPL terms. The Draw1 licence separately prohibits charging for Draw1 or modified Draw1 software while allowing artists to sell original artwork created with Draw1. Audit every shipped Qt library, plugin, framework, notice, source offer, and relinking requirement against the actual package before distribution. Refer to Qt official licensing guidance.

The custom Draw1 licence permits free redistribution only. Do not charge for the Windows or macOS application, modified builds, paid access, or a bundle fee charged specifically to obtain Draw1. Artists may sell their own original artwork made using Draw1. Third-party components retain their own licence rights and obligations.


