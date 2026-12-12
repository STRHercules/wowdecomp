# Format metadata credits

RigidSimulation statically links the vendored Bullet 3.25 collision/dynamics/math
sources, upstream commit 2c204c49e56ed15ec5fcfa71d199ab6d6570b3f5. Bullet is by
Erwin Coumans and contributors, distributed under its preserved zlib license:
third_party/bullet/LICENSE.txt. Its source files remain unmodified; the local
root CMake wrapper and the M3 adapter are separate additions.

`schema/structures.xml` is copied from this workspace's `M3_to_M2/m3studio/structures.xml`. Its full original header credits are preserved. The schema identifies SC2Mapster/m3addon as the original source and credits Florian Koeberle, NiNtoxicated, Leruster, Witchsong, Teal, Blue Isle Studios, Volcore, Sixen, der_Ton, MrMoonKr, Skizot, Phygit, ufoZ, the SC2Mapster community, CaptainD001, Talv, TangorCraft, Solstice245 and Renee. See the XML header for full names and references.

`Schema.generated.inc` contains generated field metadata. The native implementation does not import a Python parser at runtime. Format interpretation is cross-referenced with the supplied SweetScape M3.bt revision 1.02.

`shaders/StandardSurface.hlsl` ports SC2 Model-shader formulas (specular power and Blinn response, diffuse team color,
emissive layer combine and accumulation order) from FernandoS27/Blizzard-Shaders (https://github.com/FernandoS27/Blizzard-Shaders),
Copyright (c) 2026, Fernando Sahmkow, BSD-3-Clause:

> Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
> following conditions are met: 1. Redistributions of source code must retain the above copyright notice, this list of
> conditions and the following disclaimer. 2. Redistributions in binary form must reproduce the above copyright notice,
> this list of conditions and the following disclaimer in the documentation and/or other materials provided with the
> distribution. 3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or
> promote products derived from this software without specific prior written permission.
>
> THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
> INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
> DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
> SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
> SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
> WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
> OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
