#!/usr/bin/env python3
"""
Multi-platform build script for AtlantisMajordomo

Usage:
    python build_multi.py --help                          # Show all options
    python build_multi.py                                 # Build release
    python build_multi.py --build-type debug              # Build debug
    python build_multi.py --debug                         # Enable #define DEBUG in DebugLog.cpp
    python build_multi.py --clean                         # Clean build directory
    python build_multi.py --clean-all                     # Remove all artifacts (build, venv, cache)
    python build_multi.py --clean --build-type release    # Clean and build release
    python build_multi.py --run                           # Build and run
    python build_multi.py --test                          # Build and run Catch2 tests
    python build_multi.py -g "Unix Makefiles"             # Use a specific CMake generator
"""

import argparse
import os
import re
import shutil
import signal
import subprocess
import sys
import platform as platform_module

#
# Global Vars
#

IS_WINDOWS = platform_module.system() == "Windows"
src_working_dir = os.path.dirname(os.path.realpath(__file__))
BUILD_DIR = os.path.join(src_working_dir, "build")
EXECUTABLE_NAME = "AtlantisMajordomo.exe" if IS_WINDOWS else "AtlantisMajordomo"
FALLBACK_CMAKE_GENERATOR = "Visual Studio 17 2022" if IS_WINDOWS else "Ninja"


def get_default_cmake_generator():
    """
    Read default CMake generator from user folder file.

    Hardcoded file name: cmake_build_generator.txt
    Falls back to Visual Studio 17 2022 on Windows or Ninja on Linux
    when the file is missing or empty. Configured generator names are passed
    unchanged to CMake, including newer Visual Studio versions.
    """
    generator_file = os.path.join(os.path.expanduser("~"), "cmake_build_generator.txt")

    try:
        with open(generator_file, "r", encoding="utf-8") as file:
            generator = file.read().strip()
            if generator:
                return generator
    except OSError:
        pass

    return FALLBACK_CMAKE_GENERATOR


DEFAULT_CMAKE_GENERATOR = get_default_cmake_generator()

#
# Argparse
#

parser = argparse.ArgumentParser(
    description='Build the Atlantis Majordomo project (Windows and Linux)',
    epilog='Typical usage: python build_multi.py --build-type release --run'
)

parser.add_argument(
    '--build-type',
    '-t',
    action='store',
    default='release',
    required=False,
    type=str,
    choices=['debug', 'release'],
    help='Build type (debug or release)'
)

parser.add_argument(
    '--clean',
    '-c',
    action='store_true',
    required=False,
    help='Clean build artifacts before building'
)

parser.add_argument(
    '--run',
    '-r',
    action='store_true',
    required=False,
    help='Run the executable after building'
)

parser.add_argument(
    '--test',
    action='store_true',
    help='Build and run Catch2 tests after building the application'
)

parser.add_argument(
    '--generator',
    '-g',
    action='store',
    default=DEFAULT_CMAKE_GENERATOR,
    required=False,
    type=str,
    help='CMake generator to use (default: from ~/cmake_build_generator.txt or platform default)'
)

parser.add_argument(
    '--verbose',
    '-v',
    action='store_true',
    required=False,
    default=False,
    help='Verbose output'
)

parser.add_argument(
    '--clean-all',
    action='store_true',
    required=False,
    help='Remove all build artifacts and virtual environment (full cleanup)'
)

parser.add_argument(
    '--debug',
    action='store_true',
    required=False,
    default=False,
    help='Enable #define DEBUG in src/DebugLog.cpp (default: off when not specified)'
)

args = parser.parse_args()
invoked_without_arguments = len(sys.argv) == 1


def describe_windows_return_code(return_code):
    """
    Convert Windows process return codes into more informative diagnostics.
    """
    unsigned_code = return_code & 0xFFFFFFFF

    known_codes = {
        0xC0000005: "Access violation (invalid memory read/write)",
        0xC000001D: "Illegal instruction",
        0xC0000094: "Integer divide by zero",
        0xC00000FD: "Stack overflow",
        0xC0000409: "Stack buffer overrun / fast-fail",
        0xC0000135: "Missing dependency (DLL not found)",
    }

    description = known_codes.get(unsigned_code)
    hex_code = f"0x{unsigned_code:08X}"

    if description:
        return f"{hex_code} ({description})"

    return hex_code

#
# Functions
#


def stop_command_tree(process):
    """Stop only the command and descendants started by this workflow."""
    if IS_WINDOWS:
        script = r"""
$ErrorActionPreference = 'Stop'
function Stop-CommandTree([int]$ProcessId) {
    $children = @(Get-CimInstance Win32_Process -Filter "ParentProcessId = $ProcessId")
    foreach ($child in $children) {
        Stop-CommandTree $child.ProcessId
    }
    $target = Get-Process -Id $ProcessId -ErrorAction SilentlyContinue
    if ($null -ne $target) {
        Stop-Process -Id $ProcessId -Force -ErrorAction Stop
        Wait-Process -InputObject $target -Timeout 10 -ErrorAction Stop
    }
}
Stop-CommandTree """ + str(process.pid)
        cleanup = subprocess.run(
            ["powershell.exe", "-NoProfile", "-NonInteractive", "-Command", script],
            shell=False,
        )
        if cleanup.returncode != 0:
            raise RuntimeError(
                f"Could not stop command process tree (PID {process.pid}); "
                "check for remaining child processes"
            )
    else:
        try:
            os.killpg(process.pid, signal.SIGKILL)
        except ProcessLookupError:
            pass
    process.wait()


def execute_cmd(cmd, description=""):
    """
    Execute a shell command and handle errors.

    Args:
        cmd: Command to execute
        description: Description of what the command does
    """
    if description:
        print(f"\n{'='*60}")
        print(f"[*] {description}")
        print(f"{'='*60}")

    command_display = cmd if isinstance(cmd, str) else " ".join(cmd)
    if args.verbose:
        print(f"[CMD] {command_display}\n")

    process_options = (
        {"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP}
        if IS_WINDOWS else {"start_new_session": True}
    )
    process = subprocess.Popen(cmd, shell=False, **process_options)
    try:
        return_code = process.wait()
    except KeyboardInterrupt:
        stop_command_tree(process)
        raise

    if return_code != 0:
        details = f"return code {return_code}"
        if IS_WINDOWS:
            details += f" [{describe_windows_return_code(return_code)}]"

        raise RuntimeError(f"Command failed with {details}: {command_display}")


def normalize_path(path):
    return os.path.normcase(os.path.normpath(path))


def is_stale_cmake_cache():
    """
    Check whether the cache uses a different source directory or generator.
    """
    cache_file = os.path.join(BUILD_DIR, "CMakeCache.txt")
    if not os.path.isfile(cache_file):
        return False

    cached_source = None
    cached_generator = None
    try:
        with open(cache_file, "r", encoding="utf-8", errors="ignore") as file:
            for line in file:
                if line.startswith("CMAKE_HOME_DIRECTORY:INTERNAL="):
                    cached_source = line.split("=", 1)[1].strip()
                elif line.startswith("CMAKE_GENERATOR:INTERNAL="):
                    cached_generator = line.split("=", 1)[1].strip()
    except OSError:
        return False

    return (
        cached_source is not None
        and normalize_path(cached_source) != normalize_path(src_working_dir)
    ) or (
        cached_generator is not None and cached_generator != args.generator
    )


def clean():
    """
    Clean build directory.
    """
    if os.path.exists(BUILD_DIR):
        print(f"[*] Removing build directory: {BUILD_DIR}")
        shutil.rmtree(BUILD_DIR, ignore_errors=True)
        print("[+] Build directory cleaned")
    else:
        print("[-] Build directory does not exist, nothing to clean")


def clean_all():
    """
    Comprehensive cleanup - remove build directory,
    virtual environment, and cache files.
    """
    targets = [
        (BUILD_DIR, "build directory"),
        (os.path.join(src_working_dir, ".venv"), "virtual environment"),
        (os.path.join(src_working_dir, ".cmake"), "CMake cache"),
        (os.path.join(src_working_dir, "__pycache__"), "Python cache"),
    ]

    cleaned_any = False
    for target_path, description in targets:
        if os.path.exists(target_path):
            print(f"[*] Removing {description}: {target_path}")
            if os.path.isdir(target_path):
                shutil.rmtree(target_path, ignore_errors=True)
            else:
                os.remove(target_path)
            print(f"[+] {description} cleaned")
            cleaned_any = True

    if not cleaned_any:
        print("[-] No artifacts found to clean")


def bump_about_version():
    """
    Increment the kAboutVersion patch number in each known header.
    Handles both the Win32 header (wchar_t) and the Qt header (const char*).
    Both files are bumped independently so they stay up-to-date on every build.
    """
    headers = [
        (
            os.path.join(src_working_dir, "include", "GUI", "Win32", "MainWindowWin.hpp"),
            re.compile(
                r'(static constexpr wchar_t kAboutVersion\[\] = L")([0-9]+)\.([0-9]+)\.([0-9]+)(";)',
                re.MULTILINE
            ),
        ),
        (
            os.path.join(src_working_dir, "include", "GUI", "Qt", "MainWindowQt.hpp"),
            re.compile(
                r'(static constexpr const char\* kAboutVersion = ")([0-9]+)\.([0-9]+)\.([0-9]+)(";)',
                re.MULTILINE
            ),
        ),
    ]

    any_found = False

    for header_path, version_pattern in headers:
        if not os.path.isfile(header_path):
            continue

        with open(header_path, "r", encoding="utf-8") as file:
            content = file.read()

        match = version_pattern.search(content)
        if match is None:
            continue

        major = int(match.group(2))
        minor = int(match.group(3))
        patch = int(match.group(4)) + 1
        new_version = f"{major}.{minor}.{patch}"

        updated_content = version_pattern.sub(
            rf'\g<1>{new_version}\g<5>',
            content,
            count=1
        )

        with open(header_path, "w", encoding="utf-8", newline="") as file:
            file.write(updated_content)

        print(f"[*] Updated {os.path.basename(header_path)} version to {new_version}")
        any_found = True

    if not any_found:
        raise RuntimeError("Could not locate kAboutVersion in any known header file")


def set_main_debug_define(debug_enabled):
    """
    Toggle '#define DEBUG' in src/DebugLog.cpp.

    Args:
        debug_enabled: True to enable DEBUG, False to comment it out
    """
    debuglog_cpp_path = os.path.join(src_working_dir, "src", "DebugLog.cpp")
    if not os.path.isfile(debuglog_cpp_path):
        raise RuntimeError(f"DebugLog.cpp not found: {debuglog_cpp_path}")

    with open(debuglog_cpp_path, "r", encoding="utf-8") as file:
        lines = file.readlines()

    define_pattern = re.compile(r"^\s*(//\s*)?#define\s+DEBUG\s*$")
    ifdef_pattern = re.compile(r"^\s*#ifdef\s+DEBUG\s*$")

    cleaned_lines = [line for line in lines if not define_pattern.match(line)]

    insertion_index = None
    for index, line in enumerate(cleaned_lines):
        if ifdef_pattern.match(line):
            insertion_index = index
            break

    if insertion_index is None:
        raise RuntimeError("Could not locate '#ifdef DEBUG' in src/DebugLog.cpp")

    desired_line = "#define DEBUG\n" if debug_enabled else "// #define DEBUG\n"
    cleaned_lines.insert(insertion_index, desired_line)

    if cleaned_lines != lines:
        with open(debuglog_cpp_path, "w", encoding="utf-8", newline="") as file:
            file.writelines(cleaned_lines)

    print(f"[*] DEBUG define in src/DebugLog.cpp set to: {'on' if debug_enabled else 'off'}")


def configure():
    """
    Configure CMake project.
    """
    os.makedirs(BUILD_DIR, exist_ok=True)

    if is_stale_cmake_cache():
        print("[!] Detected CMake cache for a different source directory or generator")
        print("[*] Cleaning build directory before configure")
        clean()
        os.makedirs(BUILD_DIR, exist_ok=True)

    # Visual Studio generators are multi-configuration and don't use CMAKE_BUILD_TYPE
    is_vs_generator = "Visual Studio" in args.generator

    if is_vs_generator:
        cmake_cmd = [
            "cmake",
            "-G", args.generator,
            "-S", src_working_dir,
            "-B", BUILD_DIR,
        ]
    else:
        cmake_cmd = [
            "cmake",
            "-G", args.generator,
            f"-DCMAKE_BUILD_TYPE={args.build_type.capitalize()}",
            "-S", src_working_dir,
            "-B", BUILD_DIR,
        ]

    cmake_cmd.append(f"-DATLANTIS_BUILD_TESTS={'ON' if args.test else 'OFF'}")
    execute_cmd(cmake_cmd, f"Configuring CMake ({args.generator})")


def build():
    """
    Build the project.
    """
    cmake_cmd = ["cmake", "--build", BUILD_DIR, "--config", args.build_type.capitalize()]
    execute_cmd(cmake_cmd, f"Building AtlantisMajordomo ({args.build_type})")


def find_executable(executable_name=EXECUTABLE_NAME):
    """
    Find the built executable.

    Args:
        executable_name: Filename to locate; defaults to the application.

    Returns:
        Path to the executable or None if not found
    """
    possible_paths = [
        os.path.join(BUILD_DIR, args.build_type.capitalize(), executable_name),
        os.path.join(BUILD_DIR, executable_name),
        os.path.join(BUILD_DIR, args.build_type.capitalize()),
    ]

    for path in possible_paths:
        if os.path.isfile(path):
            return path
        # Check if it's a directory, look for exe inside
        if os.path.isdir(path):
            exe_path = os.path.join(path, executable_name)
            if os.path.isfile(exe_path):
                return exe_path

    return None


def run():
    """
    Run the compiled executable.
    """
    exe_path = find_executable()

    if exe_path is None:
        print("[-] ERROR: Could not find executable!")
        print(f"[*] Searched in: {BUILD_DIR}")
        sys.exit(1)

    print(f"[+] Found executable: {exe_path}")
    execute_cmd([exe_path], "Running AtlantisMajordomo")


def run_tests():
    """
    Run Catch2 once, reporting every independent case and its duration.
    """
    test_name = "AtlantisMajordomoTests.exe" if IS_WINDOWS else "AtlantisMajordomoTests"
    test_executable = find_executable(test_name)
    if test_executable is None:
        raise RuntimeError(f"Could not find Catch2 test executable in: {BUILD_DIR}")

    execute_cmd(
        [test_executable, "--durations", "yes"],
        "Running Catch2 tests"
    )


def main():
    """
    Main entry point.
    """
    try:
        if invoked_without_arguments:
            # Explicitly enforce default behavior when no CLI arguments are provided.
            args.build_type = 'release'
            args.clean = False
            args.run = False
            args.clean_all = False
            args.debug = False

        # Handle --clean-all first
        if args.clean_all:
            clean_all()
            sys.exit(0)

        # Check if CMake is available
        try:
            subprocess.run(["cmake", "--version"], capture_output=True, check=True)
        except (subprocess.CalledProcessError, FileNotFoundError):
            print("[-] ERROR: CMake is not installed or not in PATH")
            print("[*] Please install CMake from https://cmake.org/download/")
            sys.exit(1)

        print(f"[*] Working directory: {src_working_dir}")
        print(f"[*] Platform: {platform_module.system()}")
        print(f"[*] Build type: {args.build_type}")
        print(f"[*] CMake generator: {args.generator}")
        print(f"[*] DEBUG macro mode: {'on' if args.debug else 'off'}")
        if invoked_without_arguments:
            print("[*] No arguments provided; running standard release build")

        # Clean if requested
        if args.clean:
            clean()

        set_main_debug_define(args.debug)

        bump_about_version()

        # Configure and build
        configure()
        build()

        print("\n[+] Build completed successfully!")

        if args.test:
            run_tests()

        # Run if requested
        if args.run:
            run()

    except RuntimeError as e:
        print(f"\n[-] ERROR: {e}")
        sys.exit(1)
    except KeyboardInterrupt:
        print("\n[-] Build cancelled by user")
        sys.exit(1)
    except Exception as e:
        print(f"\n[-] ERROR: Unexpected error: {e}")
        sys.exit(1)


if __name__ == "__main__":
    main()
