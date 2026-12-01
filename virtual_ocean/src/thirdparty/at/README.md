# Acoustics Toolbox: BELLHOP

*This section written by Claude*

The sources of BELLHOP (the 2D ray tracer, `bellhop.exe`) and `toasc.exe` from Michael Porter's [Acoustics Toolbox](http://oalib.hlsresearch.com/AcousticsToolbox/), from the copy in lamss-shared `src/thirdparty/at`, imported with that history. Licensed under the GNU General Public License, version 3 or later, as the toolbox's [`index.htm`](index.htm) says. Only the files these two programs need are carried: `Bellhop/` (2D) and `misc/`; the other models, BELLHOP3D, the manuals and the tests are not. In lamss3 the file-root strings are 1024 characters, not 80, as iBellhop passes full paths, and `ReduceStep2D`'s step `h` is `INTENT( INOUT )`, as it is read on entry (with `INTENT( OUT )` gfortran 13 discarded it, so every ray crept forward at 10⁻⁵ of its step and ran out of storage).

netsim's iBellhop runs both programs, for uSimPassiveSonar's ray acoustics (the `bellhop` mission component). They are built when CMake finds a Fortran compiler (`gfortran`); the toolbox's own warnings are silenced.
