# Building UMBRAL

    git clone --recursive https://github.com/albertoroda/umbral-fm1
    cd umbral-fm1
    python3 -m pip install Pillow

## The simulator and the tests

A C compiler and Python 3 are enough:

    tests/run_tests.sh              # builds the host simulator and runs every script in app/tests

## The firmware

    base/tools/setup_toolchain.sh   # JieLi's toolchain and the three SDK files the package needs
    ./build.sh --release 3.39       # app/build/umbral-3.39.fwsc

The toolchain is for Linux on x86-64; on a Mac the build runs it in a container (Docker Desktop). `JIELI_TOOLCHAIN` and
`AC79_SDK` say where the toolchain and the SDK are, if they are somewhere else. fm1-base's README has the details.

## A release

Push a tag `vX.Y`. `.github/workflows/release.yml` builds the package on GitHub with the shared FM-1 builder
([zvenson/fm1-build](https://github.com/zvenson/fm1-build)), runs the tests, signs where it was built from and makes
a draft release. Publish it once that very package has been installed on a real FM-1.
