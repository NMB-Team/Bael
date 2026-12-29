#!/usr/bin/env python3
import argparse
import json
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

MODULES = ("audio", "video", "opengl", "vulkan", "webgpu", "d3d11", "d3d12", "fsr", "dlss")


def legacy_compiler(env):
	version = env.get("VCTOOLSVERSION", "")
	tools = env.get("VCTOOLSINSTALLDIR")
	if not version.startswith("14.44.") or not tools or not env.get("VSINSTALLDIR") or env.get("VSCMD_ARG_TGT_ARCH", "").lower() != "x64":
		return None
	compiler = Path(tools) / "bin" / "Hostx64" / "x64" / "cl.exe"
	active = shutil.which("cl.exe", path=env.get("PATH", ""))
	return compiler if active and compiler.is_file() and Path(active).resolve() == compiler.resolve() else None


def activate_legacy_msvc():
	env = dict(os.environ)
	compiler = legacy_compiler(env)
	if compiler is None:
		installer = Path(env.get("PROGRAMFILES(X86)", r"C:\Program Files (x86)")) / "Microsoft Visual Studio" / "Installer"
		vswhere = installer / "vswhere.exe"
		if not vswhere.is_file():
			found = shutil.which("vswhere.exe")
			if not found:
				raise ValueError("Visual Studio Installer (vswhere.exe) was not found. Install MSVC v143 14.44 and the Windows SDK.")
			vswhere = Path(found)
		result = subprocess.run([str(vswhere), "-products", "*", "-prerelease", "-format", "json", "-utf8"], check=True, capture_output=True)
		instances = json.loads(result.stdout.decode("utf-8-sig"))
		# discard a previously activated developer prompt before switching toolsets
		clean = dict(env)
		if "__VSCMD_PREINIT_PATH" in clean:
			clean["PATH"] = clean["__VSCMD_PREINIT_PATH"]
		for key in list(clean):
			if key.startswith(("VSCMD_", "__VSCMD_", "VCTOOLS", "WINDOWSSDK", "UNIVERSALCRT", "UCRT", "FRAMEWORKDIR", "FRAMEWORKVERSION")) or key in (
				"VSINSTALLDIR", "VCINSTALLDIR", "VISUALSTUDIOVERSION", "DEVENVDIR", "VCTARGETSPATH", "EXTENSIONSDKDIR", "NETFXSDKDIR", "INCLUDE", "LIB", "LIBPATH", "WINDOWSLIBPATH", "VSCMD_VER"):
				clean.pop(key)
		for instance in instances:
			install = Path(instance["installationPath"])
			vcvars = install / "VC" / "Auxiliary" / "Build" / "vcvarsall.bat"
			toolsets = install / "VC" / "Tools" / "MSVC"
			if not vcvars.is_file() or not any((path / "bin" / "Hostx64" / "x64" / "cl.exe").is_file() for path in toolsets.glob("14.44.*")):
				continue
			result = subprocess.run([clean.get("COMSPEC", "cmd.exe"), "/d", "/u", "/c", "call", str(vcvars), "x64", "-vcvars_ver=14.44", ">nul", "&&", "set"], env=clean, capture_output=True)
			if result.returncode != 0:
				continue
			activated = {}
			for line in result.stdout.decode("utf-16le", errors="replace").lstrip("\ufeff").splitlines():
				key, separator, value = line.partition("=")
				if separator and key:
					activated[key.upper()] = value
			compiler = legacy_compiler(activated)
			if compiler is not None:
				env = activated
				break
		if compiler is None:
			raise ValueError("MSVC v143 14.44 x64 could not be activated. Install the matching toolset and Windows SDK in Visual Studio Installer.")

	# Visual Studio can supply CMake and Ninja even when they are not on PATH
	install = Path(env["VSINSTALLDIR"])
	cmake_tools = install / "Common7" / "IDE" / "CommonExtensions" / "Microsoft" / "CMake"
	for name, directory in (("cmake.exe", cmake_tools / "CMake" / "bin"), ("ninja.exe", cmake_tools / "Ninja")):
		if not shutil.which(name, path=env.get("PATH", "")) and (directory / name).is_file():
			env["PATH"] = str(directory) + os.pathsep + env["PATH"]
		if not shutil.which(name, path=env.get("PATH", "")):
			raise ValueError(f"{name} was not found. Install CMake and Ninja or the Visual Studio CMake tools.")
	os.environ.clear()
	os.environ.update(env)
	print(f"Using MSVC {env['VCTOOLSVERSION']} (x64): {compiler}", flush=True)
	return compiler


def refresh_legacy_cache(configure, build, compiler):
	cache = build / "CMakeCache.txt"
	if not cache.is_file() or "--fresh" in configure:
		return
	values = {}
	for line in cache.read_text(encoding="utf-8", errors="replace").splitlines():
		if not line.startswith(("#", "//")) and ":" in line and "=" in line:
			key, _, value = line.partition("=")
			values[key.split(":", 1)[0]] = value
	compilers = (values.get("CMAKE_C_COMPILER"), values.get("CMAKE_CXX_COMPILER"))
	if values.get("CMAKE_GENERATOR") != "Ninja" or any(not cached or Path(cached).resolve() != compiler.resolve() for cached in compilers):
		print("Refreshing legacy CMake cache for Ninja and MSVC 14.44", flush=True)
		configure.append("--fresh")


def resolve_modules(selection):
	requested = {name.strip().lower() for name in selection.split(",")}
	unknown = requested.difference((*MODULES, "platform"))
	if unknown:
		valid = ", ".join(("platform", *MODULES))
		raise ValueError(f"unknown module(s): {', '.join(repr(name) for name in sorted(unknown))}. Choose from {valid}")

	requested.discard("platform")
	resolved = requested.copy()
	if "video" in resolved:
		resolved.add("audio")
	if "fsr" in resolved and resolved.isdisjoint(("d3d12", "vulkan")):
		resolved.add("vulkan")
	if "dlss" in resolved and resolved.isdisjoint(("d3d11", "d3d12", "vulkan")):
		resolved.add("vulkan")

	added = resolved - requested
	if added:
		print(f"Added backend dependencies: {', '.join(sorted(added))}", flush=True)
	return resolved


def installed_paths(manifest, output):
	if not manifest.is_file():
		return set()

	output = output.resolve()
	paths = (Path(line) for line in manifest.read_text(encoding="utf-8").splitlines() if line)
	paths = (path.parent.resolve() / path.name for path in paths)
	return {path for path in paths if output in path.parents}


def install_native(root, build, output, config, modules):
	manifest = build / "install_manifest.txt"
	previous = installed_paths(manifest, output)
	subprocess.run(["cmake", "--install", str(build), "--config", config, "--prefix", str(output)], cwd=root, check=True)
	current = installed_paths(manifest, output)

	if modules is not None:
		expected = {"bael.hdll", *(f"{name}.bael" for name in modules)}
		actual = {path.name for path in current if path.suffix in (".bael", ".hdll") and path.is_file()}
		if actual != expected:
			raise ValueError(f"expected native files [{', '.join(sorted(expected))}], found [{', '.join(sorted(actual))}]")

	for obsolete in previous - current:
		obsolete.unlink(missing_ok=True)


def run_tests(root, build, config, selection):
	command = ["ctest", "--test-dir", str(build), "-C", config]
	if selection != "all":
		command.extend(["-L", f"^{selection}$"])

	result = subprocess.run([*command, "--show-only=json-v1"], cwd=root, check=True, capture_output=True, text=True)
	if not json.loads(result.stdout)["tests"]:
		raise ValueError(f"no CTest tests registered for {selection}")

	subprocess.run([*command, "--output-on-failure"], cwd=root, check=True)


def main():
	parser = argparse.ArgumentParser(description="Build Bael and open the compiled binaries folder")
	parser.add_argument("--preset", help="CMake configure preset (auto-detected by default)")
	parser.add_argument("--jobs", type=int, help="maximum parallel build jobs")
	parser.add_argument("--config", choices=("Release", "Debug"))
	parser.add_argument("--minta-root", type=Path)
	parser.add_argument("--minta-library", type=Path)
	parser.add_argument("--no-open", action="store_true")
	parser.add_argument("--modules", help="comma-separated native modules; use platform for bael.hdll alone")
	parser.add_argument("--test", nargs="?", const="all", choices=("all", "platform", "integration", *MODULES),
		help="enable and run CTest, optionally for one module")
	parser.add_argument("cmake_args", nargs=argparse.REMAINDER, help="extra CMake options after --")
	args = parser.parse_args()
	config = args.config or ("Debug" if args.preset and args.preset.endswith("-debug") else "Release")

	root = Path(__file__).resolve().parent.parent
	system = platform.system()
	if system not in ("Windows", "Linux", "Darwin"):
		parser.error("this launcher supports Windows, Linux, and macOS")
	if args.jobs is not None and args.jobs < 1:
		parser.error("--jobs must be positive")

	if system == "Darwin":
		host = "macos-arm64" if platform.machine().lower() in ("arm64", "aarch64") else "macos-x64"
	elif system == "Windows":
		host = "windows-arm64" if platform.machine().lower() in ("arm64", "aarch64") else "windows-x64"
	else:
		host = "linux"

	preset = args.preset or host + "-" + config.lower()
	legacy_compiler_path = None
	if preset == "windows-legacy-x64-release":
		if system != "Windows":
			parser.error("the Windows legacy preset requires a Windows development host")
		legacy_compiler_path = activate_legacy_msvc()

	selection = args.modules
	if selection is None and args.test not in (None, "all", "integration"):
		selection = args.test

	modules = resolve_modules(selection) if selection is not None else None
	profile = preset
	if modules is not None:
		if args.test in MODULES and args.test not in modules:
			parser.error(f"--test {args.test} requires {args.test} to be enabled")
		profile += "-" + ("-".join(sorted(modules)) or "platform")

	build = root / "build" / "launcher" / profile
	output = root / "build" / "bin" / profile
	configure = ["cmake", "--preset", preset, "-B", str(build), "-DHDLL_DESTINATION=."]
	if modules is not None:
		configure.append(f"-DBAEL_BUILD_VMA={'ON' if 'vulkan' in modules else 'OFF'}")

	minta = args.minta_root
	if minta is None and not (build / "CMakeCache.txt").exists():
		minta = Path(os.environ.get("BAEL_MINTA_ROOT", root.parent / "minta"))
	if minta is not None:
		configure.append(f"-DBAEL_MINTA_ROOT={minta.resolve()}")
	if args.minta_library is not None:
		configure.append(f"-DBAEL_MINTA_LIBRARY={args.minta_library.resolve()}")

	extra = args.cmake_args
	configure.extend(extra[1:] if extra[:1] == ["--"] else extra)
	if modules is not None:
		configure.extend(f"-DBAEL_BUILD_{name.upper()}={'ON' if name in modules else 'OFF'}" for name in MODULES)
	if args.test:
		configure.append("-DBAEL_BUILD_TESTS=ON")

	if legacy_compiler_path is not None:
		refresh_legacy_cache(configure, build, legacy_compiler_path)
		configure.extend(f"-DCMAKE_{language}_COMPILER={legacy_compiler_path.as_posix()}" for language in ("C", "CXX"))

	subprocess.run(configure, cwd=root, check=True)
	command = ["cmake", "--build", str(build), "--config", config]

	jobs = args.jobs or (1 if system == "Windows" else min(8, os.cpu_count() or 1))
	command.extend(["--parallel", str(jobs)])
	subprocess.run(command, cwd=root, check=True)
	if args.test:
		run_tests(root, build, config, args.test)

	install_native(root, build, output, config, modules)
	print(f"Binaries: {output}", flush=True)

	if not args.no_open:
		if system == "Windows":
			os.startfile(output)
		elif system == "Darwin":
			subprocess.run(["open", str(output)], check=True)
		elif shutil.which("xdg-open") and (os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY")):
			subprocess.run(["xdg-open", str(output)], check=True)

if __name__ == "__main__":
	try:
		main()
	except subprocess.CalledProcessError as error:
		sys.exit(error.returncode)
	except (OSError, ValueError) as error:
		sys.exit(f"error: {error}")
