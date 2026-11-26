# Third-party code

The standalone Z80 instruction core in `third_party/superzazu` is
superzazu/z80 at `d64fe10a2274e5e40019b1086bf7d8990cbc5f23`, with the
documented local patches in that directory's `VENDORED.txt`. Copyright
2019 Nicolas Allemand; MIT license. The complete license is retained in
[`third_party/superzazu/LICENSE`](third_party/superzazu/LICENSE).

The CAT702 and serial MCU providers adapt the following MAME sources at
revision `182207084d1e54dad27d7e67df251f68b90195b3`:

- `src/devices/machine/cat702.cpp` (copyright smf)
- `src/mame/sony/znmcu.cpp` and `znmcu.h` (copyright smf)

The standalone DSP16A interpreter and QSound glue in `src/sound` adapt
`src/devices/cpu/dsp16/dsp16.{h,cpp}`, `dsp16core.{h,ipp}` and
`src/devices/sound/qsound.cpp` at the same revision (copyright Vas Crabb,
BSD-3-Clause). They execute externally supplied firmware and do not contain
firmware. MAME device registration, scheduler, debugger, dynamic compiler and
memory framework are excluded. The instruction cache, instruction phases,
arithmetic and serial/parallel timing are retained. Upstream uncertainties
include accumulator rounding, overflow flags and DAC channel selection.
Unsupported instructions and peripheral modes fail explicitly.

Copyright (c) Vas Crabb. All rights reserved. The following BSD-3-Clause terms
also apply to these adapted files.

Those adapted files are licensed under BSD-3-Clause. They do not include device
firmware or security key dumps. Their upstream notice and license follow.

Copyright (c) smf. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this
   list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright notice,
   this list of conditions and the following disclaimer in the documentation
   and/or other materials provided with the distribution.
3. Neither the name of the copyright holder nor the names of its contributors
   may be used to endorse or promote products derived from this software without
   specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE
FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL
DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER
CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY,
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
