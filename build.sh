#!/usr/bin/env bash

set -euo pipefail

case "$OSTYPE" in
    msys* | cygwin*)
        readonly PLATFORM=windows
        readonly ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -W)"
        readonly C_COMPILER="clang-cl"
        readonly CXX_COMPILER="clang-cl"
        readonly WRAPPER_LIBRARY="ufeel_wrapper.dll"
        readonly WRAPPER_BUILD_DIR="bin"
        readonly DETECTION_LIBRARY="ufeel_detection_library.lib"
        readonly PACKAGE_LIBRARY_DIR="."
        readonly LIBRARY_PATH_VARIABLE="PATH"
        ;;
    *)
        readonly PLATFORM=linux
        readonly ROOT_DIR="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")" && pwd)"
        readonly C_COMPILER="clang-22"
        readonly CXX_COMPILER="clang++-22"
        readonly WRAPPER_LIBRARY="libufeel_wrapper.so"
        readonly WRAPPER_BUILD_DIR="Wrapper"
        readonly DETECTION_LIBRARY="libufeel_detection_library.a"
        readonly PACKAGE_LIBRARY_DIR="dependencies"
        readonly LIBRARY_PATH_VARIABLE="LD_LIBRARY_PATH"
        ;;
esac
readonly BUILD_ROOT="${ROOT_DIR}/build"
readonly PACKAGE_ROOT="${ROOT_DIR}/package"
readonly CACHE_ROOT="${ROOT_DIR}/.cache"
readonly DEPS_SCRIPT="${ROOT_DIR}/build-deps.sh"
readonly CSHARP_TEST_HARNESS_PROJECT="${ROOT_DIR}/tests/test-harnesses/csharp/UFeel.TestHarness"
readonly CPP_TEST_HARNESS_PROJECT="${ROOT_DIR}/tests/test-harnesses/cpp"
readonly CSHARP_TESTS_PROJECT="${ROOT_DIR}/tests/unit/csharp/UFeel.Core.Tests"
readonly GENERATOR="Ninja"
readonly FEATURES=(emotions eye-tracking speech-to-text heart-rate hand-tracking body-tracking face-recognition)
readonly COVERAGE_LINE_TARGET=90
readonly COVERAGE_BRANCH_TARGET=80

configuration="Release"
clean=false
command=""
declare -a cmake_extra=()
declare -a adapters=()
declare -a speech_languages=()
video_path=""
declare -A feature_state=(
    [emotions]=ON
    [eye-tracking]=ON
    [speech-to-text]=ON
    [heart-rate]=ON
    [hand-tracking]=ON
    [body-tracking]=ON
    [face-recognition]=ON
)
feature_selection=false

feature_option_name()
{
    printf '%s' "$1" | tr '[:lower:]-' '[:upper:]_'
}

usage()
{
    cat <<'EOF'
Usage: ./build.sh [options] <command> [-- <CMake options>]

Commands:
  all                     Configure, build, and package
  configure               Configure a build directory
  build                   Build a configured directory
  package                 Install a built package
  test                    Run all tests that need no camera, microphone or fixed port
  test-unit               Run C++ unit tests
  test-integration        Run C++ integration tests
  test-e2e                Run C++ end-to-end tests (hardware: camera, microphone, ports)
  test-csharp             Build and package the library, then run the C# adapter tests against it with coverage.
                          A package built at another path, such as in Docker, is used as is
  test-harness            Build and run the interactive test harness (C#, or --adapter cpp).
                          A package built at another path, such as in Docker, is used as is
  test-feature-matrix     Build, package and test every feature configuration
  test-sanitizers         Run the native tests of "test" with AddressSanitizer and UBSan (Linux only)
  coverage                Run the native tests of "test" and report their coverage
  format                  Format C++ files
  check-format            Report unformatted C++ files without changing them
  lint                    Run clang-tidy on the sources and tests, then check-format
                          (lint --no-tests skips the tests, lint --fix applies both fixes)
  fix                     Same as lint --fix
  include-fix             Run include-what-you-use fixes
  deps                    Run build-deps.sh: build the dependencies into .cache/deps (done automatically)
  clean                   Remove build and package directories (keeps .cache)

Options:
  --config CONFIG         Debug or Release (default: Release)
  --clean                 Remove the selected build/package state first
  --feature FEATURE       Build only this feature (repeatable)
  --without FEATURE       Disable this feature (repeatable)
  --all-features          Enable every feature
  --adapter ADAPTER       Also package this adapter with the package of this platform, in package/<config>/adapters (repeatable)
  --speech-language LANG  Package only this speech model language, e.g. fr or en-us (repeatable)
  --video PATH            test-harness: play this MJPEG .avi or image sequence instead of the camera
  -h, --help              Show this help

Features:
  emotions, eye-tracking, speech-to-text, heart-rate, hand-tracking, body-tracking,
  face-recognition
EOF
    printf '\nAdapters:\n  %s\n' "$(available_adapters | paste -sd ' ')"
}

error()
{
    printf 'error: %s\n' "$*" >&2
    exit 1
}

hint()
{
    printf 'hint: %s\n' "$*" >&2
}

require_command()
{
    command -v "$1" >/dev/null 2>&1 ||
        error "required command '$1' is not installed"
}

require_commands()
{
    local tool
    for tool in "$@"; do
        require_command "$tool"
    done
}

remove_generated()
{
    local directory
    for directory in "$@"; do
        [[ -e "$directory" ]] || continue
        rm -rf "$directory" 2>/dev/null ||
            error "cannot remove $directory, check its ownership and permissions"
    done
}

valid_feature()
{
    local feature="$1"
    local candidate
    for candidate in "${FEATURES[@]}"; do
        [[ "$candidate" == "$feature" ]] && return 0
    done
    return 1
}

set_feature()
{
    local feature="$1"
    valid_feature "$feature" ||
        error "unknown feature '$feature' (choose: ${FEATURES[*]})"
    feature_state["$feature"]="$2"
}

available_adapters()
{
    local list
    for list in "$ROOT_DIR"/Adapters/*/CMakeLists.txt; do
        [[ -f "$list" ]] && basename "$(dirname "$list")"
    done
}

valid_adapter()
{
    local adapter="$1"
    local candidate
    while IFS= read -r candidate; do
        [[ "$candidate" == "$adapter" ]] && return 0
    done < <(available_adapters)
    return 1
}

add_adapter()
{
    local adapter="$1"
    valid_adapter "$adapter" ||
        error "unknown adapter '$adapter' (choose: $(available_adapters | paste -sd ' '))"
    adapters+=("$adapter")
}

parse_args()
{
    while (($#)); do
        case "$1" in
            -h|--help)
                usage
                exit 0
                ;;
            --config)
                (($# >= 2)) || error "--config requires Debug or Release"
                configuration="$2"
                shift
                ;;
            --config=*)
                configuration="${1#*=}"
                ;;
            --clean)
                clean=true
                ;;
            --all-features)
                for feature in "${FEATURES[@]}"; do
                    feature_state["$feature"]=ON
                done
                feature_selection=false
                ;;
            --feature)
                (($# >= 2)) || error "--feature requires a feature name"
                if [[ "$feature_selection" == false ]]; then
                    for feature in "${FEATURES[@]}"; do
                        feature_state["$feature"]=OFF
                    done
                    feature_selection=true
                fi
                set_feature "$2" ON
                shift
                ;;
            --feature=*)
                if [[ "$feature_selection" == false ]]; then
                    for feature in "${FEATURES[@]}"; do
                        feature_state["$feature"]=OFF
                    done
                    feature_selection=true
                fi
                set_feature "${1#*=}" ON
                ;;
            --without)
                (($# >= 2)) || error "--without requires a feature name"
                set_feature "$2" OFF
                shift
                ;;
            --without=*)
                set_feature "${1#*=}" OFF
                ;;
            --adapter)
                (($# >= 2)) || error "--adapter requires an adapter name"
                add_adapter "$2"
                shift
                ;;
            --adapter=*)
                add_adapter "${1#*=}"
                ;;
            --speech-language)
                (($# >= 2)) || error "--speech-language requires a language"
                speech_languages+=("$2")
                shift
                ;;
            --speech-language=*)
                speech_languages+=("${1#*=}")
                ;;
            --video)
                (($# >= 2)) || error "--video requires a path"
                video_path="$2"
                shift
                ;;
            --video=*)
                video_path="${1#*=}"
                ;;
            --)
                shift
                cmake_extra+=("$@")
                break
                ;;
            configure|build|package|all|test|clean|deps|format|check-format|lint|fix|include-fix|\
            test-unit|test-integration|test-e2e|test-harness|test-csharp|\
            test-feature-matrix|test-sanitizers|coverage)
                [[ -z "$command" ]] || error "only one command may be specified"
                command="$1"
                ;;
            *)
                if [[ -n "$command" ]]; then
                    cmake_extra+=("$1")
                else
                    error "unknown command or option '$1'"
                fi
                ;;
        esac
        shift
    done
    [[ -n "$command" ]] || {
        usage
        exit 0
    }
    [[ "$configuration" == Debug || "$configuration" == Release ]] ||
        error "configuration must be Debug or Release"
    [[ -z "$video_path" || "$command" == test-harness ]] || error "--video only applies to test-harness"
}

build_dir()
{
    printf '%s/%s' "$BUILD_ROOT" "${1,,}"
}

package_dir()
{
    printf '%s/%s/%s' "$PACKAGE_ROOT" "${1,,}" "$PLATFORM"
}

configured_elsewhere()
{
    local directory="$1"
    local cache="$directory/CMakeCache.txt"
    [[ -f "$cache" ]] || return 1
    local cache_directory
    cache_directory="$(sed -n 's/^CMAKE_CACHEFILE_DIR:INTERNAL=//p' "$cache")"
    [[ ! "$cache_directory" -ef "$directory" ]]
}

is_configured()
{
    local directory="$1"
    [[ -f "$directory/build.ninja" ]] && ! configured_elsewhere "$directory"
}

discard_foreign_build()
{
    local directory="$1"
    configured_elsewhere "$directory" || return 0
    printf '%s was configured at another path, such as in the Docker container, reconfiguring it\n' "$directory" >&2
    rm -rf "$directory" 2>/dev/null ||
        error "cannot remove $directory, run './build.sh clean' where it was built (in the container for a Docker build)"
}

require_configured()
{
    local directory="$1"
    is_configured "$directory" ||
        error "$directory is not configured here, run './build.sh configure --config ${2:-$configuration}'"
}

require_built()
{
    local directory="$1"
    require_configured "$directory"
    [[ -f "$directory/$WRAPPER_BUILD_DIR/$WRAPPER_LIBRARY" ]] ||
        error "$directory is not built, run './build.sh build --config ${2:-$configuration}'"
}

require_package()
{
    local directory="$1"
    [[ -f "$directory/$WRAPPER_LIBRARY" ]] ||
        error "$directory is not packaged, run './build.sh all --config ${2:-$configuration}'"
}

feature_options()
{
    local feature
    for feature in "${FEATURES[@]}"; do
        printf '%s\n' "-DUFEEL_ENABLE_$(feature_option_name "$feature")=${feature_state[$feature]}"
    done
}

library_path()
{
    local path
    local -a existing=()
    for path in "$@"; do
        [[ -d "$path" ]] || continue
        [[ "$PLATFORM" == windows ]] && path="$(cygpath -u "$path")"
        existing+=("$path")
    done
    [[ -n "${!LIBRARY_PATH_VARIABLE:-}" ]] && existing+=("${!LIBRARY_PATH_VARIABLE}")
    (IFS=:; printf '%s' "${existing[*]}")
}

runtime_path()
{
    local package_directory="${1:-}"
    if [[ -n "$package_directory" ]]; then
        library_path "$package_directory/$PACKAGE_LIBRARY_DIR"
    elif [[ "$PLATFORM" == windows ]]; then
        library_path "$(dependencies_prefix)/bin"
    else
        library_path "$(dependencies_prefix)/lib"
    fi
}

run()
{
    printf '+'
    printf ' %q' "$@"
    printf '\n'
    "$@"
}

run_with_environment()
{
    local name="$1"
    local value="$2"
    shift 2
    printf '+ env %q=%q' "$name" "$value"
    printf ' %q' "$@"
    printf '\n'
    env "$name=$value" "$@"
}

compiler_launcher_options()
{
    command -v ccache >/dev/null 2>&1 || return 0
    printf '%s\n' -DCMAKE_C_COMPILER_LAUNCHER=ccache -DCMAKE_CXX_COMPILER_LAUNCHER=ccache
}

deps_script()
{
    UFEEL_GENERATOR="$GENERATOR" \
        UFEEL_C_COMPILER="$C_COMPILER" \
        UFEEL_CXX_COMPILER="$CXX_COMPILER" \
        "$DEPS_SCRIPT" "$@"
}

dependencies_prefix()
{
    deps_script --print-prefix
}

configure_project()
{
    local directory="$1"
    shift
    discard_foreign_build "$directory"
    local prefix
    prefix="$(deps_script)"
    local -a launcher=()
    mapfile -t launcher < <(compiler_launcher_options)
    run cmake -S "$ROOT_DIR" -B "$directory" -G "$GENERATOR" \
        "-DCMAKE_C_COMPILER=$C_COMPILER" \
        "-DCMAKE_CXX_COMPILER=$CXX_COMPILER" \
        -DCMAKE_POLICY_VERSION_MINIMUM=3.5 \
        "-DUFEEL_DEPS_PREFIX=$prefix" \
        "${launcher[@]}" "$@"
}

speech_languages_value()
{
    if ((${#speech_languages[@]})); then
        (IFS=';'; printf '%s' "${speech_languages[*]}")
    else
        printf all
    fi
}

configure()
{
    local directory="${1:-$(build_dir "$configuration")}"
    "$clean" && remove_generated "$directory"
    local -a options=()
    mapfile -t options < <(feature_options)
    configure_project "$directory" \
        "-DCMAKE_BUILD_TYPE=$configuration" \
        -DUFEEL_BUILD_TESTS=OFF \
        "-DUFEEL_ADAPTERS=$(IFS=';'; printf '%s' "${adapters[*]}")" \
        "-DUFEEL_SPEECH_LANGUAGES=$(speech_languages_value)" \
        "${options[@]}" "${cmake_extra[@]}"
}

build()
{
    local directory="${1:-$(build_dir "$configuration")}"
    require_configured "$directory"
    run cmake --build "$directory" --parallel
}

package()
{
    local directory="${1:-$(build_dir "$configuration")}"
    local destination="${2:-$(package_dir "$configuration")}"
    local release_directory adapter
    release_directory="$(dirname "$destination")"
    require_built "$directory"
    remove_generated "$destination" "$release_directory/adapters"
    run cmake --install "$directory" --prefix "$destination"
    run cmake --install "$directory" --prefix "$release_directory" --component adapters
    for adapter in "$release_directory"/adapters/*/; do
        [[ -d "$adapter" ]] || continue
        run mkdir -p "$adapter$PLATFORM"
        run cp -al "$destination/." "$adapter$PLATFORM/"
    done
}

update_package()
{
    local directory package_directory
    directory="$(build_dir "$configuration")"
    package_directory="$(package_dir "$configuration")"
    if configured_elsewhere "$directory" && [[ -f "$package_directory/$WRAPPER_LIBRARY" ]]; then
        printf 'Using %s as is: it was built at another path, such as in the Docker container, rebuild it there\n' \
            "$package_directory" >&2
        return
    fi
    is_configured "$directory" || configure
    build
    package
}

test_harness()
{
    ((${#adapters[@]} <= 1)) || error "test-harness runs the harness of one --adapter"
    local adapter="${adapters[0]:-csharp}"
    local package_directory

    package_directory="$(package_dir "$configuration")"

    case "$adapter" in
        csharp) require_commands dotnet ;;
        cpp) ;;
        *) error "adapter '$adapter' has no test harness (choose: csharp cpp)" ;;
    esac

    if [[ -n "$video_path" ]]; then
        [[ -e "$video_path" || "$video_path" == *%* ]] || error "video file not found: $video_path"
        video_path="$(realpath -m "$video_path")"
        [[ "$PLATFORM" == windows ]] && video_path="$(cygpath -m "$video_path")"
    fi

    update_package

    case "$adapter" in
        csharp) csharp_test_harness "$package_directory" ;;
        cpp) cpp_test_harness "$package_directory" ;;
    esac
}

csharp_test_harness()
{
    local package_directory="$1"

    run dotnet build "$CSHARP_TEST_HARNESS_PROJECT" \
        --configuration "$configuration"

    run_with_environment UFEEL_PACKAGE_PATH "$package_directory/$WRAPPER_LIBRARY" \
        env "$LIBRARY_PATH_VARIABLE=$(runtime_path "$package_directory")" UFEEL_VIDEO_PATH="$video_path" \
        dotnet run \
            --project "$CSHARP_TEST_HARNESS_PROJECT" \
            --configuration "$configuration" \
            --no-build
}

test_csharp()
{
    local package_directory
    package_directory="$(package_dir "$configuration")"

    update_package

    local directory="$BUILD_ROOT/coverage-csharp"
    remove_generated "$directory"
    run_with_environment UFEEL_PACKAGE_DIR "$package_directory" \
        env PULSE_SERVER=unix:/nonexistent/ufeel-test-pulse \
            DBUS_SYSTEM_BUS_ADDRESS=unix:path=/nonexistent/ufeel-test-system-bus \
        dotnet test "$CSHARP_TESTS_PROJECT" --configuration "$configuration" \
            --collect "XPlat Code Coverage" \
            --settings "$CSHARP_TESTS_PROJECT/coverage.runsettings" \
            --results-directory "$directory"
    report_csharp_coverage "$directory"
}

report_csharp_coverage()
{
    local directory="$1"
    local -a reports=("$directory"/*/coverage.cobertura.xml)
    [[ -f "${reports[0]}" ]] || error "the C# tests wrote no coverage report"
    local rates
    rates="$(sed -n 's/.*<coverage line-rate="\([0-9.]*\)" branch-rate="\([0-9.]*\)".*/\1 \2/p' "${reports[0]}")"
    [[ -n "$rates" ]] || error "unreadable coverage report: ${reports[0]}"
    local lines
    local branches
    read -r lines branches < <(awk '{ printf "%.2f %.2f\n", $1 * 100, $2 * 100 }' <<<"$rates")
    write_coverage_summary "$directory" "$lines" "$branches"
}

cpp_test_harness()
{
    local package_directory="$1"
    local directory="$BUILD_ROOT/test-harness/cpp/${configuration,,}"
    local -a launcher=()
    mapfile -t launcher < <(compiler_launcher_options)
    discard_foreign_build "$directory"
    run cmake -S "$CPP_TEST_HARNESS_PROJECT" -B "$directory" -G "$GENERATOR" \
        "-DCMAKE_C_COMPILER=$C_COMPILER" \
        "-DCMAKE_CXX_COMPILER=$CXX_COMPILER" \
        "-DCMAKE_BUILD_TYPE=$configuration" \
        "-DUFEEL_PACKAGE_DIR=$package_directory" \
        "${launcher[@]}"
    run cmake --build "$directory" --parallel
    run_with_environment UFEEL_VIDEO_PATH "$video_path" \
        env "$LIBRARY_PATH_VARIABLE=$(runtime_path "$package_directory")" "$directory/ufeel_test_harness"
}

configure_test_build()
{
    local directory="${1:-$BUILD_ROOT/tests}"
    "$clean" && remove_generated "$directory"
    local -a options=()
    mapfile -t options < <(feature_options)
    configure_project "$directory" \
        "-DCMAKE_BUILD_TYPE=$configuration" \
        -DUFEEL_BUILD_TESTS=ON \
        "${options[@]}"
}

run_native_tests()
{
    local directory="$BUILD_ROOT/tests"
    configure_test_build "$directory"
    build "$directory"
    run_with_environment "$LIBRARY_PATH_VARIABLE" "$(runtime_path)" \
        ctest --test-dir "$directory" --output-on-failure "$@" \
        --parallel "$(nproc --ignore=1)"
}

test_all()
{
    run_native_tests --label-exclude '^hardware$'
}

test_unit()
{
    run_native_tests --label-regex '^unit$'
}

test_integration()
{
    run_native_tests --label-regex '^integration$'
}

test_e2e()
{
    run_native_tests --label-regex '^hardware$'
}

coverage_binary()
{
    local directory="$1"
    local path="$2"
    if [[ "$PLATFORM" == windows ]]; then
        printf '%s/bin/%s.exe' "$directory" "${path##*/}"
    else
        printf '%s/%s' "$directory" "$path"
    fi
}

run_native_tests_with_coverage()
{
    require_commands cmake ctest
    local directory="$BUILD_ROOT/coverage"
    local old_configuration="$configuration"
    configuration=Debug
    configure_project "$directory" \
        -DCMAKE_BUILD_TYPE=Debug \
        -DUFEEL_BUILD_TESTS=ON -DUFEEL_ENABLE_COVERAGE=ON
    build "$directory"
    rm -f "$directory"/coverage-*.profraw
    run_with_environment LLVM_PROFILE_FILE "$directory/coverage-%p.profraw" \
        env "$LIBRARY_PATH_VARIABLE=$(runtime_path)" \
        ctest --test-dir "$directory" --label-exclude '^hardware$' --output-on-failure \
        --parallel "$(nproc --ignore=1)"
    local profdata
    local cov
    profdata="$(command -v llvm-profdata-22 || command -v llvm-profdata)" ||
        error "llvm-profdata is required for coverage"
    cov="$(command -v llvm-cov-22 || command -v llvm-cov)" ||
        error "llvm-cov is required for coverage"
    printf '%s\n' "$directory"/coverage-*.profraw >"$directory/profiles.txt"
    run "$profdata" merge -sparse --input-files="$directory/profiles.txt" -o "$directory/coverage.profdata"
    local -a objects=()
    local test
    for test in \
        tests/unit/cpp/Wrapper/run_wrapper_unit_tests \
        tests/integration/cpp/run_library_integration_tests \
        tests/integration/cpp/run_wrapper_integration_tests \
        tests/e2e/cpp/run_wrapper_e2e_tests \
        tests/unit/cpp/Adapters/cpp/run_cpp_adapter_unit_tests; do
        objects+=("-object=$(coverage_binary "$directory" "$test")")
    done
    local -a report=(
        "$cov" report "$(coverage_binary "$directory" tests/unit/cpp/Library/run_library_unit_tests)"
        "${objects[@]}"
        -object="$directory/$DETECTION_LIBRARY"
        -object="$directory/$WRAPPER_BUILD_DIR/$WRAPPER_LIBRARY"
        -instr-profile="$directory/coverage.profdata"
        -ignore-filename-regex='([/\\](tests|_deps|\.cache|usr)[/\\]|googletest|3rdparty[/\\]|Microsoft Visual Studio|Windows Kits)'
    )
    run "${report[@]}"
    "${report[@]}" -use-color=false >"$directory/coverage-report.txt"
    report_coverage_targets "$directory"
    configuration="$old_configuration"
}

report_coverage_targets()
{
    local directory="$1"
    local lines
    local branches
    read -r lines branches < <(
        awk '$1 == "TOTAL" { printf "%.2f %.2f\n", $10, $13 }' "$directory/coverage-report.txt"
    )
    write_coverage_summary "$directory" "$lines" "$branches"
}

write_coverage_summary()
{
    local directory="$1"
    awk -v lines="$2" -v branches="$3" \
        -v lineTarget="$COVERAGE_LINE_TARGET" -v branchTarget="$COVERAGE_BRANCH_TARGET" \
        -v summary="$directory/coverage-summary.txt" '
        BEGIN {
            printf "line %.2f %d\nbranch %.2f %d\n", lines, lineTarget, branches, branchTarget \
                > summary
            printf "\nCoverage: lines %.2f%% (target %d%%), branches %.2f%% (target %d%%)\n",
                lines, lineTarget, branches, branchTarget
            if (lines < lineTarget)
                printf "warning: line coverage is below the %d%% target\n", lineTarget
            if (branches < branchTarget)
                printf "warning: branch coverage is below the %d%% target\n", branchTarget
        }
    '
}

test_feature_matrix()
{
    local matrix="$BUILD_ROOT/matrix"
    local packages="$PACKAGE_ROOT/matrix"
    remove_generated "$matrix" "$packages"
    local name feature
    for name in all "${FEATURES[@]}"; do
        local directory="$matrix/$name"
        local destination="$packages/$name"
        local -a options=()
        for feature in "${FEATURES[@]}"; do
            [[ "$name" == all || "$name" == "$feature" ]] &&
                options+=("-DUFEEL_ENABLE_$(feature_option_name "$feature")=ON") ||
                options+=("-DUFEEL_ENABLE_$(feature_option_name "$feature")=OFF")
        done
        configure_project "$directory" \
            -DCMAKE_BUILD_TYPE=Release \
            -DUFEEL_BUILD_TESTS=ON \
            "${options[@]}"
        run cmake --build "$directory" --parallel
        run cmake --install "$directory" --prefix "$destination"
        run_with_environment "$LIBRARY_PATH_VARIABLE" "$(runtime_path "$destination")" \
            ctest --test-dir "$directory" --label-exclude '^hardware$' --output-on-failure \
            --parallel "$(nproc --ignore=1)"
    done
}

test_sanitizers()
{
    local directory="$BUILD_ROOT/sanitizers"
    "$clean" && remove_generated "$directory"
    local -a options=()
    mapfile -t options < <(feature_options)
    configure_project "$directory" \
        -DCMAKE_BUILD_TYPE=Debug \
        -DUFEEL_BUILD_TESTS=ON \
        -DUFEEL_ENABLE_SANITIZERS=ON \
        "${options[@]}"
    build "$directory"
    run_with_environment "$LIBRARY_PATH_VARIABLE" "$(runtime_path)" \
        env ASAN_OPTIONS=detect_leaks=1:strict_string_checks=1 \
        UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
        "LSAN_OPTIONS=suppressions=$ROOT_DIR/tests/sanitizers/lsan.supp" \
        ctest --test-dir "$directory" --label-exclude '^hardware$' --output-on-failure \
        --parallel "$(nproc --ignore=1)"
}

collect_format_sources()
{
    local -n collected="$1"
    shift
    if (("$#")); then
        collected=("$@")
        return
    fi
    local file
    while IFS= read -r -d '' file; do collected+=("$file"); done < <(
        find "$ROOT_DIR/Library" "$ROOT_DIR/Wrapper" "$ROOT_DIR/Adapters" "$ROOT_DIR/tests" -type f \
            \( -name '*.cpp' -o -name '*.hpp' -o -name '*.h' \) -print0
    )
}

format_sources()
{
    local -a sources=()
    collect_format_sources sources "$@"
    run clang-format -i "${sources[@]}"
}

check_format()
{
    local -a sources=()
    collect_format_sources sources "$@"
    run clang-format --dry-run --Werror "${sources[@]}"
}

static_analysis()
{
    local include_tests=true
    local apply_fixes=false
    local -a targets=()
    local target

    for target in "$@"; do
        case "$target" in
            --no-tests) include_tests=false ;;
            --fix) apply_fixes=true ;;
            *) targets+=("$target") ;;
        esac
    done

    local directory
    if "$include_tests"; then
        directory="$BUILD_ROOT/tests"
        if is_configured "$directory"; then
            run cmake --build "$directory" --target build.ninja
        else
            configure_test_build "$directory"
        fi
    else
        directory="$(build_dir Release)"
    fi

    require_configured "$directory"

    if ((${#targets[@]} == 0)); then
        targets=(Library/.* Wrapper/.* Adapters/.*)
        "$include_tests" && targets+=( 'tests/(unit|integration|e2e)/.*' )
    fi

    local -a options=(
        run-clang-tidy -quiet
        -p "$directory"
        -header-filter='.*(Library|Wrapper|Adapters|tests/(unit|integration|e2e))/.*'
    )
    "$apply_fixes" && options+=(-fix '-warnings-as-errors=-*')
    [[ -t 1 ]] && options+=(-use-color=1)
    [[ -n "${UFEEL_CLANG_TIDY:-}" ]] && options+=(-clang-tidy-binary "$UFEEL_CLANG_TIDY")

    run "${options[@]}" "${targets[@]}"
}

lint()
{
    local apply_fixes=false
    local has_targets=false
    local -a format_targets=()
    local argument
    for argument in "$@"; do
        case "$argument" in
            --fix) apply_fixes=true ;;
            --no-tests) ;;
            *)
                has_targets=true
                [[ -f "$argument" ]] && format_targets+=("$argument")
                ;;
        esac
    done
    local status=0
    static_analysis "$@" || status=1
    if ! "$has_targets" || ((${#format_targets[@]})); then
        if "$apply_fixes"; then
            format_sources "${format_targets[@]}" || status=1
        else
            check_format "${format_targets[@]}" || status=1
        fi
    fi
    return "$status"
}

include_fix()
{
    local directory
    directory="$(build_dir Release)"
    require_configured "$directory"
    local -a targets=("$ROOT_DIR/Library" "$ROOT_DIR/Wrapper" "$ROOT_DIR/Adapters/cpp")
    (("$#" == 0)) || targets=("$@")
    printf '+'
    printf ' %q' iwyu_tool.py -p "$directory" "${targets[@]}"
    printf ' |'
    printf ' %q' fix_includes.py --nocomments --nosafe_headers
    printf '\n'
    iwyu_tool.py -p "$directory" "${targets[@]}" |
        fix_includes.py --nocomments --nosafe_headers
}

dispatch()
{
    case "$command" in
        configure) configure ;;
        build) build ;;
        package) package ;;
        all) configure; build; package ;;
        test) test_all ;;
        clean) remove_generated "$BUILD_ROOT" "$PACKAGE_ROOT" ;;
        deps) deps_script ;;
        format) format_sources "${cmake_extra[@]}" ;;
        check-format) check_format "${cmake_extra[@]}" ;;
        lint) lint "${cmake_extra[@]}" ;;
        fix) lint --fix "${cmake_extra[@]}" ;;
        include-fix) include_fix "${cmake_extra[@]}" ;;
        test-unit) test_unit ;;
        test-integration) test_integration ;;
        test-e2e) test_e2e ;;
        test-harness) test_harness ;;
        test-csharp) test_csharp ;;
        test-feature-matrix) test_feature_matrix ;;
        test-sanitizers) test_sanitizers ;;
        coverage) run_native_tests_with_coverage ;;
        *) error "unsupported command '$command'" ;;
    esac
}

parse_args "$@"
export CCACHE_DIR="${CCACHE_DIR:-$CACHE_ROOT/ccache}"
if [[ "$PLATFORM" == windows && "$command" == test-sanitizers ]]; then
    error "$command is Linux only"
fi
case "$command" in
    clean) ;;
    format|check-format) require_commands clang-format ;;
    lint|fix) require_commands cmake run-clang-tidy clang-format ;;
    include-fix) require_commands cmake iwyu_tool.py fix_includes.py ;;
    test-unit|test-integration|test-e2e|coverage) require_commands cmake ctest ;;
    test) require_commands cmake ctest ;;
    test-harness) require_commands cmake ;;
    test-csharp) require_commands cmake dotnet ;;
    test-feature-matrix|test-sanitizers) require_commands cmake ctest ;;
    *) require_commands cmake ;;
esac
dispatch
