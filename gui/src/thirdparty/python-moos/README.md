python-moos
===========
python bindings for [MOOS](https://github.com/themoos/core-moos)

# Build Statuses
|OS       |Build Status|
|:--------|-----------:|
|Linux/OSX|[![Build Status](https://travis-ci.org/msis/python-moos.svg)](https://travis-ci.org/msis/python-moos)|
|Windows  |[![Build status](https://ci.appveyor.com/api/projects/status/ad0jwpij0xhikh5f?svg=true)](https://ci.appveyor.com/project/msis/python-moos)|

# Build Instructions
Clone the repository:

```
git clone https://github.com/msis/python-moos.git python-moos
```

Build and install python-moos:

```
cd python-moos
python setup.py build
python setup.py install
```

# In lamss3

*This section written by Claude*

From GobySoft/lamss-shared `src/thirdparty/msis/python-moos` (added there 2020-08-12), a copy of [msis/python-moos](https://github.com/msis/python-moos) 0.0.1, imported with its history. Its license is the GNU Lesser General Public License, version 2.1 (`LICENSE`). It gives the Display Center's Python programs their MOOS client, `pymoos`; the PyPI `pymoos` package has no wheels or source for Python 3.11 and later.

The gui toolbox builds it with CMake, not `setup.py`, when apt's `pybind11-dev` and `python3-dev` are installed (option `LAMSS_GUI_PYMOOS`), and installs `pymoos` into `<prefix>/lib/python3/dist-packages`.

Changes in lamss3: clang-format; `CMakeLists.txt` finds apt's pybind11 instead of the vendored copy (left out, with `setup.py` and the upstream CI and conda files) and needs CMake 3.15; two stray `BASE:` labels became `BASE::` calls, the unused `nice` parameter of `Close` is unnamed and the deprecated `PyEval_InitThreads()` (a no-op since Python 3.7) is gone, so it builds with `-Wall -Wextra -Werror`.
