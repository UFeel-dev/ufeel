#!/usr/bin/env bash

set -euo pipefail

case "$OSTYPE" in
    msys* | cygwin*)
        readonly PLATFORM=windows
        readonly ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -W)"
        readonly DEFAULT_C_COMPILER=clang-cl
        readonly DEFAULT_CXX_COMPILER=clang-cl
        readonly VOSK_URL="https://github.com/alphacep/vosk-api/releases/download/v0.3.45/vosk-win64-0.3.45.zip"
        readonly VOSK_SHA256="f1dcc9cca460630f81ea8f71794f69c80bed6556d2a4e6237b5785e1d2dff34b"
        ;;
    *)
        readonly PLATFORM=linux
        readonly ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
        readonly DEFAULT_C_COMPILER=clang-22
        readonly DEFAULT_CXX_COMPILER=clang++-22
        readonly VOSK_URL="https://github.com/alphacep/vosk-api/releases/download/v0.3.45/vosk-linux-x86_64-0.3.45.zip"
        readonly VOSK_SHA256="bbdc8ed85c43979f6443142889770ea95cbfbc56cffb5c5dcd73afa875c5fbb2"
        ;;
esac
readonly SCRIPT_PATH="${ROOT_DIR}/$(basename -- "${BASH_SOURCE[0]}")"
readonly CACHE_ROOT="${ROOT_DIR}/.cache"
readonly DEPS_ROOT="${CACHE_ROOT}/deps"
readonly DOWNLOAD_ROOT="${CACHE_ROOT}/downloads"
readonly CPR_SOURCE="${ROOT_DIR}/3rdparty/cpr"
readonly PORTAUDIO_SOURCE="${ROOT_DIR}/3rdparty/portaudio"
readonly DBUS_URL="https://dbus.freedesktop.org/releases/dbus/dbus-1.16.2.tar.xz"
readonly DBUS_SHA256="0ba2a1a4b16afe7bceb2c07e9ce99a8c2c3508e5dec290dbb643384bd6beb7e2"
readonly OPENCV_URL="https://github.com/opencv/opencv/archive/refs/tags/4.8.1.tar.gz"
readonly OPENCV_SHA256="62f650467a60a38794d681ae7e66e3e8cfba38f445e0bf87867e2f2cdc8be9d5"
readonly OPENCV_MODULES="core,imgproc,imgcodecs,videoio,dnn,objdetect,calib3d,features2d,flann"
readonly TFLITE_URL="https://github.com/tensorflow/tensorflow/archive/refs/tags/v2.15.0.tar.gz"
readonly TFLITE_SHA256="9cec5acb0ecf2d47b16891f8bc5bc6fbfdffe1700bdadc0d9ebe27ea34f0c220"
readonly PSIMD_URL="https://github.com/Maratyszcza/psimd/archive/072586a71b55b7f8c584153d223e95687148a900.tar.gz"
readonly PSIMD_SHA256="f6c4dab91ae9a03b3019e7cab0572743afd0e1b6e75b97fcca50259c737c924e"
readonly FLATBUFFERS_URL="https://github.com/google/flatbuffers/archive/0100f6a5779831fa7a651e4b67ef389a8752bd9b.tar.gz"
readonly FLATBUFFERS_SHA256="85db3520acc4010b21984e2fb5ead3ec0d2c48df8009b614cb73562a82846554"
readonly GENERATOR="${UFEEL_GENERATOR:-Ninja}"
readonly C_COMPILER="${UFEEL_C_COMPILER:-$DEFAULT_C_COMPILER}"
readonly CXX_COMPILER="${UFEEL_CXX_COMPILER:-$DEFAULT_CXX_COMPILER}"

export CCACHE_DIR="${CCACHE_DIR:-$CACHE_ROOT/ccache}"

usage()
{
    cat <<'EOF'
Usage: ./build-deps.sh [--print-prefix]

Builds the dependencies once into .cache/deps/<key> and prints that prefix: the 3rdparty submodules (cpr with its built-in curl, PortAudio with ALSA and PulseAudio on Linux, WASAPI, WMME, DirectSound and WDM-KS on Windows), OpenCV 4.8.1 and TensorFlow Lite 2.15.0 from their release archives, the official Vosk 0.3.45 binaries and, on Linux, a static libdbus. Archives are checked against their SHA-256 and kept in .cache/downloads. The key covers the submodule sources, the compilers, Meson on Linux and this script, so nothing is rebuilt while they are unchanged. Building needs cmake, ninja and git, and meson and patchelf on Linux.

Options:
  --print-prefix   Print the prefix without building
  -h, --help       Show this help

Environment:
  UFEEL_C_COMPILER, UFEEL_CXX_COMPILER, UFEEL_GENERATOR, CCACHE_DIR
EOF
}

error()
{
    printf 'error: %s\n' "$*" >&2
    exit 1
}

run()
{
    printf '+' >&2
    printf ' %q' "$@" >&2
    printf '\n' >&2
    "$@" >&2
}

compiler_launcher_options()
{
    command -v ccache >/dev/null 2>&1 || return 0
    printf '%s\n' -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
}

download()
{
    local url="$1"
    local destination="$2"
    if command -v curl >/dev/null 2>&1; then
        run curl -fsSL --retry 3 -o "$destination" "$url"
    elif command -v wget >/dev/null 2>&1; then
        run wget -q -O "$destination" "$url"
    else
        error "curl or wget is required to download $url"
    fi
}

fetch_archive()
{
    local url="$1"
    local sha256="$2"
    local name="$3"
    local build_directory="$4"
    local archive="$DOWNLOAD_ROOT/${name}-${url##*/}"
    local source="$build_directory/sources/$name"
    mkdir -p "$DOWNLOAD_ROOT" "$source.part"
    if [[ ! -f "$archive" ]] || ! sha256sum --check --quiet <<<"$sha256  $archive" 2>/dev/null; then
        download "$url" "$archive.part"
        sha256sum --check --quiet <<<"$sha256  $archive.part" ||
            error "SHA-256 mismatch for $url"
        mv "$archive.part" "$archive"
    fi
    (cd "$source.part" && cmake -E tar xf "$archive")
    mv "$source.part"/*/ "$source"
    rm -rf "$source.part"
    printf '%s' "$source"
}

curl_source()
{
    local build_directory="$1"
    local declaration url sha256
    declaration="$(sed -n '/FetchContent_Declare(curl/,/)/p' "$CPR_SOURCE/CMakeLists.txt")"
    url="$(grep -oP 'URL \K\S+' <<<"$declaration" | head -n 1)"
    sha256="$(grep -oP 'SHA256=\K[0-9a-f]{64}' <<<"$declaration")"
    [[ -n "$url" && -n "$sha256" ]] ||
        error "cannot read the curl URL and SHA-256 from $CPR_SOURCE/CMakeLists.txt"
    fetch_archive "$url" "$sha256" curl "$build_directory"
}

source_state()
{
    local directory="$1"
    [[ -f "$directory/CMakeLists.txt" ]] ||
        error "$directory is missing, run 'git submodule update --init --recursive'"
    if [[ "$(git -C "$directory" rev-parse --show-toplevel 2>/dev/null)" == "$directory" ]]; then
        git -C "$directory" rev-parse HEAD
        git -C "$directory" status --porcelain --untracked-files=no | sha256sum
    else
        find "$directory" -type f ! -path '*/.git/*' -print0 | sort -z | xargs -0 sha256sum | sha256sum
    fi
}

check_compiler()
{
    local compiler="$1"
    local hint="install Clang 22 so that clang-22 and clang++-22 are on PATH, see Requirements in README.md"
    [[ "$PLATFORM" == windows ]] &&
        hint="run setup-windows.ps1 from PowerShell, see the Windows quick start in README.md"
    command -v "$compiler" >/dev/null 2>&1 || error "$compiler not found: $hint"
    local version major
    version="$("$compiler" --version | head -n 1)"
    major="$(sed -nE 's/.*clang version ([0-9]+).*/\1/p' <<<"$version")"
    [[ -n "$major" ]] && ((major >= 22)) || error "$compiler is '$version', the build needs Clang 22 or later: $hint"
}

check_windows_toolchain()
{
    local directory output
    directory="$(mktemp -d)"
    printf '#include <cstdio>\nint main() { std::puts("ok"); }\n' >"$directory/check.cpp"
    output="$(cd "$directory" && "$CXX_COMPILER" -nologo -EHsc check.cpp 2>&1)" && {
        rm -rf "$directory"
        return
    }
    rm -rf "$directory"
    printf '%s\n' "$output" >&2
    local component="the MSVC C++ libraries"
    grep -qE "'stdio.h' file not found|kernel32\.lib" <<<"$output" && component="the Windows SDK"
    error "$CXX_COMPILER cannot build a program (missing: $component): run setup-windows.ps1 from PowerShell, see the Windows quick start in README.md"
}

dependencies_prefix()
{
    check_compiler "$C_COMPILER"
    check_compiler "$CXX_COMPILER"
    local key
    key="$(
        {
            source_state "$CPR_SOURCE"
            source_state "$PORTAUDIO_SOURCE"
            "$C_COMPILER" --version | head -n 1
            "$CXX_COMPILER" --version | head -n 1
            [[ "$PLATFORM" == linux ]] && { meson --version 2>/dev/null || printf 'no meson\n'; }
            printf '%s\n' "$GENERATOR"
            sha256sum < "$SCRIPT_PATH"
        } | sha256sum | cut -c1-16
    )"
    printf '%s/%s' "$DEPS_ROOT" "$key"
}

build_cpr()
{
    local build_directory="$1"
    local prefix="$2"
    shift 2
    local curl_directory
    curl_directory="$(curl_source "$build_directory")"
    run cmake -S "$CPR_SOURCE" -B "$build_directory/cpr" "$@" \
        -DBUILD_SHARED_LIBS=OFF \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        "-DFETCHCONTENT_SOURCE_DIR_CURL=$curl_directory" \
        -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
        -DCPR_BUILD_TESTS=OFF \
        -DCPR_ENABLE_INSTALL=ON \
        -DCPR_ENABLE_SSL=OFF \
        -DCPR_USE_SYSTEM_CURL=OFF \
        -DCPR_ENABLE_CURL_HTTP_ONLY=ON \
        -DCPR_CURL_USE_LIBPSL=OFF \
        -DCURL_ZLIB=OFF \
        -DCURL_BROTLI=OFF \
        -DCURL_ZSTD=OFF \
        -DUSE_NGHTTP2=OFF \
        -DUSE_LIBIDN2=OFF \
        -DCURL_USE_LIBSSH2=OFF \
        -DCURL_USE_LIBSSH=OFF \
        -DCURL_USE_GSSAPI=OFF \
        -DBUILD_LIBCURL_DOCS=OFF \
        -DBUILD_MISC_DOCS=OFF \
        -DENABLE_CURL_MANUAL=OFF
    run cmake --build "$build_directory/cpr" --parallel
    run cmake --install "$build_directory/cpr" --prefix "$prefix"
    run install -D -m 644 "$curl_directory/COPYING" "$prefix/share/licenses/curl/COPYING"
}

build_portaudio()
{
    local build_directory="$1"
    local prefix="$2"
    shift 2
    if [[ "$PLATFORM" == windows ]]; then
        run cmake -S "$PORTAUDIO_SOURCE" -B "$build_directory/portaudio" "$@" \
            -DPA_BUILD_SHARED_LIBS=ON \
            -DPA_USE_ASIO=OFF
    else
        run cmake -S "$PORTAUDIO_SOURCE" -B "$build_directory/portaudio" "$@" \
            -DPA_BUILD_SHARED_LIBS=ON \
            -DPA_USE_ALSA=ON \
            -DPA_USE_PULSEAUDIO=ON \
            -DPA_USE_JACK=OFF \
            -DPA_USE_OSS=OFF \
            -DPA_USE_SNDIO=OFF
        grep -q '^PA_USE_PULSEAUDIO:BOOL=ON$' "$build_directory/portaudio/CMakeCache.txt" &&
            grep -q '^PA_USE_ALSA:BOOL=ON$' "$build_directory/portaudio/CMakeCache.txt" ||
            error "PortAudio needs the ALSA and PulseAudio development files (libasound2-dev, libpulse-dev)"
    fi
    run cmake --build "$build_directory/portaudio" --parallel
    run cmake --install "$build_directory/portaudio" --prefix "$prefix"
}

build_dbus()
{
    local build_directory="$1"
    local prefix="$2"
    local source compiler="$C_COMPILER"
    source="$(fetch_archive "$DBUS_URL" "$DBUS_SHA256" dbus "$build_directory")"
    command -v ccache >/dev/null 2>&1 && compiler="ccache $C_COMPILER"
    run env CC="$compiler" meson setup "$build_directory/dbus" "$source" \
        --prefix "$prefix" \
        --libdir lib \
        --buildtype release \
        --wrap-mode=nodownload \
        -Ddefault_library=static \
        -Dmessage_bus=false \
        -Dtools=false \
        -Dmodular_tests=disabled \
        -Dinstalled_tests=false \
        -Dsystemd=disabled \
        -Dselinux=disabled \
        -Dapparmor=disabled \
        -Dlibaudit=disabled \
        -Dx11_autolaunch=disabled \
        -Ddoxygen_docs=disabled \
        -Dxml_docs=disabled \
        -Dducktype_docs=disabled \
        -Dqt_help=disabled \
        -Dsystem_socket=/var/run/dbus/system_bus_socket
    run meson compile -C "$build_directory/dbus" dbus-1
    run meson install -C "$build_directory/dbus" --no-rebuild
    local license
    for license in COPYING LICENSES/AFL-2.1.txt LICENSES/TCL.txt LICENSES/LicenseRef-pycrypto-orig.txt; do
        run install -D -m 644 "$source/$license" "$prefix/share/licenses/dbus/${license##*/}"
    done
}

build_opencv()
{
    local build_directory="$1"
    local prefix="$2"
    shift 2
    local source
    source="$(fetch_archive "$OPENCV_URL" "$OPENCV_SHA256" opencv "$build_directory")"
    run cmake -S "$source" -B "$build_directory/opencv" "$@" \
        "-DBUILD_LIST=$OPENCV_MODULES" \
        -DBUILD_SHARED_LIBS=ON \
        -DBUILD_TESTS=OFF \
        -DBUILD_PERF_TESTS=OFF \
        -DBUILD_EXAMPLES=OFF \
        -DBUILD_DOCS=OFF \
        -DBUILD_JAVA=OFF \
        -DBUILD_opencv_apps=OFF \
        -DBUILD_opencv_python2=OFF \
        -DBUILD_opencv_python3=OFF \
        -DBUILD_ZLIB=ON \
        -DBUILD_PNG=ON \
        -DBUILD_JPEG=ON \
        -DBUILD_PROTOBUF=ON \
        -DWITH_FFMPEG=OFF \
        -DWITH_GSTREAMER=OFF \
        -DWITH_OBSENSOR=OFF \
        -DWITH_1394=OFF \
        -DWITH_GTK=OFF \
        -DWITH_QT=OFF \
        -DWITH_VTK=OFF \
        -DWITH_CUDA=OFF \
        -DWITH_OPENCL=OFF \
        -DWITH_TBB=OFF \
        -DWITH_OPENMP=OFF \
        -DWITH_EIGEN=OFF \
        -DWITH_LAPACK=OFF \
        -DWITH_TIFF=OFF \
        -DWITH_WEBP=OFF \
        -DWITH_OPENJPEG=OFF \
        -DWITH_JASPER=OFF \
        -DWITH_OPENEXR=OFF \
        -DOPENCV_GENERATE_PKGCONFIG=OFF \
        "-DOPENCV_DOWNLOAD_PATH=$DOWNLOAD_ROOT/opencv-downloads" \
        -DOPENCV_LIB_INSTALL_PATH=lib \
        -DOPENCV_BIN_INSTALL_PATH=bin \
        -DOPENCV_3P_LIB_INSTALL_PATH=lib/opencv4/3rdparty \
        -DOPENCV_INCLUDE_INSTALL_PATH=include/opencv4 \
        -DOPENCV_CONFIG_INSTALL_PATH=lib/cmake/opencv4 \
        -DOPENCV_SKIP_CMAKE_ROOT_CONFIG=ON \
        -DOPENCV_LICENSES_INSTALL_PATH=share/licenses/opencv4
    run cmake --build "$build_directory/opencv" --parallel
    run cmake --install "$build_directory/opencv" --prefix "$prefix"
    run install -D -m 644 "$source/LICENSE" "$prefix/share/licenses/opencv4/LICENSE"
}

anchor_tflite_kernel_filter()
{
    local cmake_lists="$1/tensorflow/lite/CMakeLists.txt"
    run sed -i 's#(\.\*neon\.\*|\.\*sse\.\*)#/[^/]*(neon|sse)[^/]*#' "$cmake_lists"
    grep -qF '/[^/]*(neon|sse)[^/]*' "$cmake_lists" ||
        error "cannot restrict the 4-bit kernel filter of $cmake_lists to file names"
}

build_tflite()
{
    local build_directory="$1"
    local prefix="$2"
    shift 2
    local source
    source="$(fetch_archive "$TFLITE_URL" "$TFLITE_SHA256" tensorflow "$build_directory")"
    anchor_tflite_kernel_filter "$source"
    local build="$build_directory/tflite"
    local psimd
    psimd="$(fetch_archive "$PSIMD_URL" "$PSIMD_SHA256" psimd "$build_directory")"
    local -a platform_options=()
    [[ "$PLATFORM" == windows ]] && platform_options+=(-DCMAKE_CXX_FLAGS_INIT=-DTFLITE_MMAP_DISABLED)
    run cmake -S "$source/tensorflow/lite" -B "$build" "$@" "${platform_options[@]}" \
        -DCMAKE_POSITION_INDEPENDENT_CODE=ON \
        -DTFLITE_ENABLE_XNNPACK=ON \
        "-DPSIMD_SOURCE_DIR=$psimd" \
        -DTFLITE_ENABLE_GPU=OFF \
        "-DOVERRIDABLE_FETCH_CONTENT_flatbuffers_URL=$FLATBUFFERS_URL" \
        "-DOVERRIDABLE_FETCH_CONTENT_flatbuffers_URL_HASH=SHA256=$FLATBUFFERS_SHA256"
    run cmake --build "$build" --target tensorflow-lite --parallel

    local libraries="$prefix/lib/tensorflow-lite"
    local library relative
    mkdir -p "$libraries/deps"
    while IFS= read -r -d '' library; do
        relative="${library#"$build"/}"
        if [[ "$relative" == libtensorflow-lite.a || "$relative" == tensorflow-lite.lib ]]; then
            run install -m 644 "$library" "$libraries/$relative"
        else
            run install -D -m 644 "$library" "$libraries/deps/$relative"
        fi
    done < <(find "$build" \( -name '*.a' -o -name '*.lib' \) -type f -print0)

    local header
    while IFS= read -r -d '' header; do
        install -D -m 644 "$source/$header" "$prefix/include/$header"
    done < <(cd "$source" && find tensorflow/lite -name '*.h' -print0)
    run cp -R "$build/flatbuffers/include/flatbuffers" "$prefix/include/"
    local interpreter="$prefix/include/tensorflow/lite/core/interpreter.h"
    sed -i 's/std::atomic_flag continue_invocation_{false};/std::atomic_flag continue_invocation_ = ATOMIC_FLAG_INIT;/' "$interpreter"
    grep -q 'continue_invocation_ = ATOMIC_FLAG_INIT;' "$interpreter" ||
        error "cannot patch the std::atomic_flag initialization in $interpreter"

    local licenses="$prefix/share/tensorflowlite/licenses"
    run install -D -m 644 "$source/LICENSE" "$licenses/tensorflowlite/LICENSE"
    local directory name license
    for directory in "$build"/*/; do
        name="$(basename "$directory")"
        for license in "$directory"LICENSE* "$directory"COPYING*; do
            if [[ -f "$license" ]]; then
                run install -D -m 644 "$license" "$licenses/${name%-source}/$(basename "$license")"
            fi
        done
    done
    for license in readme.txt readme2d.txt; do
        run install -D -m 644 "$build/fft2d/$license" "$licenses/fft2d/$license"
    done
}

install_vosk()
{
    local build_directory="$1"
    local prefix="$2"
    local source
    source="$(fetch_archive "$VOSK_URL" "$VOSK_SHA256" vosk "$build_directory")"
    run install -D -m 644 "$source/vosk_api.h" "$prefix/include/vosk_api.h"
    if [[ "$PLATFORM" == windows ]]; then
        run install -D -m 644 "$source/libvosk.lib" "$prefix/lib/libvosk.lib"
        local library
        for library in libvosk.dll libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll; do
            run install -D -m 755 "$source/$library" "$prefix/bin/$library"
        done
    else
        run install -D -m 755 "$source/libvosk.so" "$prefix/lib/libvosk.so"
        run patchelf --set-soname libvosk.so "$prefix/lib/libvosk.so"
    fi
}

build_dependencies()
{
    local prefix="$1"
    if [[ -f "$prefix/.complete" ]]; then
        printf 'Dependencies up to date in %s\n' "$prefix" >&2
        return
    fi
    local -a tools=(ninja git)
    [[ "$PLATFORM" == linux ]] && tools+=(meson patchelf)
    local tool
    for tool in "${tools[@]}"; do
        command -v "$tool" >/dev/null 2>&1 || error "required command '$tool' is not installed"
    done
    [[ "$PLATFORM" == windows ]] && check_windows_toolchain
    local build_directory="$prefix.build"
    rm -rf "$prefix" "$build_directory" ||
        error "cannot remove $prefix, check its ownership and permissions"
    local -a options=(
        -G "$GENERATOR"
        -DCMAKE_BUILD_TYPE=Release
        "-DCMAKE_C_COMPILER=$C_COMPILER"
        "-DCMAKE_CXX_COMPILER=$CXX_COMPILER"
        -DCMAKE_INSTALL_LIBDIR=lib
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5
    )
    mapfile -t -O "${#options[@]}" options < <(compiler_launcher_options)
    build_cpr "$build_directory" "$prefix" "${options[@]}"
    build_portaudio "$build_directory" "$prefix" "${options[@]}"
    [[ "$PLATFORM" == linux ]] && build_dbus "$build_directory" "$prefix"
    build_opencv "$build_directory" "$prefix" "${options[@]}"
    build_tflite "$build_directory" "$prefix" "${options[@]}"
    install_vosk "$build_directory" "$prefix"
    touch "$prefix/.complete"
    rm -rf "$build_directory"
}

print_only=false
while (($#)); do
    case "$1" in
        --print-prefix) print_only=true ;;
        -h|--help) usage; exit 0 ;;
        *) usage >&2; error "unknown option '$1'" ;;
    esac
    shift
done

command -v cmake >/dev/null 2>&1 || error "required command 'cmake' is not installed"
prefix="$(dependencies_prefix)"
"$print_only" || build_dependencies "$prefix"
printf '%s\n' "$prefix"
