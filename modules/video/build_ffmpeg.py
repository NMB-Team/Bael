#!/usr/bin/env python3
"""Build the pinned static video SDK once per codec selection, compiler and target."""
import argparse
import hashlib
import json
import os
import shlex
import shutil
import subprocess
import sys
import urllib.request
from pathlib import Path

FFMPEG = ("FFmpeg/FFmpeg", "74e4393595cf2b5857f0da925c4e0dd74ea306e5",
	"4ae3618b0d38a14bb8f86a6b90de63c4b6b55d4de8e812a4900d07d2188b54de")
DAV1D = ("videolan/dav1d", "6c7bee685677fd997a431302be4fea8ea4017606",
	"725d0ebe5bd19316aaaeee84a170b0f6f3930fc7cf53fa0c5bbe3c86ba1c2b15")
COMPONENTS = ("avformat", "avcodec", "swresample", "swscale", "avutil")
VIDEO_CODECS = {"h264", "vp8", "vp9", "av1"}
AUDIO_CODECS = {"aac", "opus", "vorbis"}

def run(command, cwd, env):
	print("+", shlex.join(str(arg) for arg in command), flush=True)
	subprocess.run(command, cwd=cwd, env=env, check=True)

def fetch(source, directory):
	repo, revision, digest = source
	name = repo.split("/")[1]
	archive = directory / f"{name}-{revision}.tar.gz"
	if archive.is_file() and hashlib.sha256(archive.read_bytes()).hexdigest() == digest:
		return archive

	# reuse a verified source archive from another installed codec profile
	for candidate in directory.parent.parent.glob(f"*/sources/{archive.name}"):
		if candidate != archive and candidate.is_file() and hashlib.sha256(candidate.read_bytes()).hexdigest() == digest:
			shutil.copyfile(candidate, archive)
			return archive

	pending = archive.with_suffix(".download")
	with urllib.request.urlopen(f"https://codeload.github.com/{repo}/tar.gz/{revision}", timeout=120) as response:
		with pending.open("wb") as file:
			shutil.copyfileobj(response, file)

	if hashlib.sha256(pending.read_bytes()).hexdigest() != digest:
		pending.unlink()
		raise RuntimeError(f"source hash mismatch: {repo}")

	pending.replace(archive)
	return archive

def toolchain(args):
	env = os.environ.copy()
	windows = args.system == "Windows"
	msvc = args.compiler_id == "MSVC"
	bash = None
	if windows:
		root = Path(env.get("BAEL_MSYS2_ROOT", "C:/msys64"))
		bash = root / "usr/bin/bash.exe"
		if not bash.is_file():
			raise RuntimeError("install MSYS2 (make, pkgconf, nasm) or set BAEL_MSYS2_ROOT")

		if msvc:
			compiler = Path(args.cc)
			vc = next((p for p in compiler.parents if p.name == "VC"), None)
			if vc is None:
				raise RuntimeError("cannot locate the Visual Studio VC directory")

			vcvars = vc / "Auxiliary/Build/vcvarsall.bat"
			arch = "x64" if args.arch == "x86_64" else "amd64_arm64"
			result = subprocess.check_output(
				f'call "{vcvars}" {arch} -vcvars_ver={compiler.parents[3].name} >nul && set', shell=True, text=True, errors="replace")
			for line in result.splitlines():
				if "=" in line and not line.startswith("="):
					key, value = line.split("=", 1)
					env[key.upper()] = value

		# the Visual Studio tools must precede the MSYS2 link utility
		env["PATH"] = os.pathsep.join((str(Path(args.cc).parent), str(root / "usr/bin"),
			str(root / "ucrt64/bin"), env["PATH"]))
		env["MSYS2_PATH_TYPE"] = "inherit"

	if args.system == "Darwin":
		if args.deployment_target:
			env["MACOSX_DEPLOYMENT_TARGET"] = args.deployment_target
		if args.sysroot:
			env["SDKROOT"] = args.sysroot

	env["CC"] = args.cc
	if msvc:
		env["CC"] = "cl"
	return env, bash

def build(args):
	codecs = sorted({codec.strip().lower() for codec in args.codecs.split(",")})
	selected = set(codecs)
	if not selected <= VIDEO_CODECS | AUDIO_CODECS or not selected & VIDEO_CODECS:
		raise ValueError("select supported codecs including at least one video codec")

	av1 = "av1" in selected
	cache = Path(args.cache).resolve()
	sdk = cache / "sdk"
	components = COMPONENTS + (("dav1d",) if av1 else ())
	archives = [sdk / "lib" / (f"{name}.lib" if args.compiler_id == "MSVC" else f"lib{name}.a") for name in components]
	ready = sdk / "build-info/complete.json"
	revisions = (FFMPEG, DAV1D) if av1 else (FFMPEG,)
	source_archives = [cache / "sources" / f"{repo.split('/')[1]}-{revision}.tar.gz" for repo, revision, _ in revisions]
	required = archives + source_archives + [sdk / "include/libavcodec/avcodec.h",
		sdk / "build-info/LICENSE_FFMPEG_COMPONENTS.md"]
	if av1:
		required.append(sdk / "build-info/LICENSE_DAV1D")

	if ready.is_file() and all(path.is_file() for path in required):
		try:
			info = json.loads(ready.read_text(encoding="utf-8"))
		except (OSError, ValueError):
			info = {}
		if info.get("codecs") == codecs:
			print(f"Reusing video SDK: {sdk}", flush=True)
			return

	# the caller holds the cache key lock until installation is complete
	env, bash = toolchain(args)
	if args.arch == "x86_64" and shutil.which("nasm", path=env["PATH"]) is None:
		raise RuntimeError("NASM is required for x86-64 SIMD decoding")
	sources = cache / "sources"
	sources.mkdir(parents=True, exist_ok=True)
	work = cache / "work"
	shutil.rmtree(work, ignore_errors=True)
	shutil.rmtree(sdk, ignore_errors=True)
	work.mkdir()
	sdk.mkdir()

	for revision in revisions:
		archive = fetch(revision, sources)
		run([args.cmake, "-E", "tar", "xf", str(archive)], work, env)
	ffmpeg = work / f"FFmpeg-{FFMPEG[1]}"
	jobs = str(min(8, os.cpu_count() or 1))
	dav_flags = []

	if av1:
		dav1d = work / f"dav1d-{DAV1D[1]}"
		meson = [sys.executable, "-m", "mesonbuild.mesonmain"]
		dav_build = work / "dav1d-build"
		dav_flags = ["--buildtype=release", "--default-library=static", "--libdir=lib",
			"--prefix", str(sdk), "-Db_staticpic=true", "-Denable_tools=false", "-Denable_tests=false",
			"-Denable_examples=false"]
		if args.compiler_id == "MSVC":
			dav_flags.append("-Db_vscrt=md")

		run(meson + ["setup", str(dav_build), str(dav1d)] + dav_flags, work, env)
		run(meson + ["compile", "-C", str(dav_build), "-j", jobs], work, env)
		run(meson + ["install", "-C", str(dav_build)], work, env)
		if args.compiler_id == "MSVC":
			# Meson uses .a for MSVC static archives; FFmpeg expects dav1d.lib
			(sdk / "lib/libdav1d.a").replace(sdk / "lib/dav1d.lib")

	ff_build = work / "ffmpeg-build"
	ff_build.mkdir()

	def ff_path(path):
		if not bash:
			return str(path)
		return subprocess.check_output([str(bash), "--noprofile", "--norc", "-c",
			"cygpath -u " + shlex.quote(str(path))], env=env, text=True).strip()

	env["PKG_CONFIG_PATH"] = ff_path(sdk / "lib/pkgconfig")
	if not args.vaapi:
		env["PKG_CONFIG_LIBDIR"] = env["PKG_CONFIG_PATH"]

	def ff_run(command):
		if bash:
			command = [str(bash), "--noprofile", "--norc", "-c", shlex.join(command)]
		run(command, ff_build, env)

	# MP4 supports H.264, VP9, AV1, AAC and Opus; Matroska also covers WebM
	demuxers = []
	if selected & {"h264", "vp9", "av1", "aac", "opus"}:
		demuxers.append("mov")
	if selected & {"vp8", "vp9", "av1", "opus", "vorbis"}:
		demuxers.append("matroska")

	decoders = ["libdav1d" if codec == "av1" else codec for codec in codecs]
	hwaccels = []
	flags = [
		f"--prefix={ff_path(sdk)}", "--enable-static", "--disable-shared", "--enable-pic",
		"--disable-everything", "--disable-autodetect", "--disable-gpl", "--disable-nonfree",
		"--disable-version3", "--disable-debug", "--disable-programs", "--disable-doc",
		"--disable-network", "--disable-avdevice", "--disable-avfilter",
		"--enable-avcodec", "--enable-avformat", "--enable-avutil", "--enable-swresample",
		"--enable-swscale", "--pkg-config-flags=--static",
		"--enable-parser=" + ",".join(codecs),
		"--enable-demuxer=" + ",".join(demuxers), "--enable-protocol=file",
	]
	if av1:
		flags.append("--enable-libdav1d")

	if args.compiler_id == "MSVC":
		flags += ["--toolchain=msvc", "--target-os=win64", f"--arch={args.arch}", "--extra-cflags=-MD"]
		for codec in sorted(selected & {"h264", "vp9", "av1"}):
			hwaccels.extend(f"{codec}_{backend}" for backend in ("d3d11va", "d3d11va2", "dxva2", "d3d12va"))
		if hwaccels:
			flags += ["--enable-d3d11va", "--enable-dxva2", "--enable-d3d12va"]
	elif args.system == "Darwin":
		flags.append(f"--cc={args.cc}")
		hwaccels = [f"{codec}_videotoolbox" for codec in sorted(selected & {"h264", "vp9", "av1"})]
		if hwaccels:
			flags.append("--enable-videotoolbox")
	else:
		flags += [f"--cc={args.cc}", "--extra-cflags=-ffunction-sections -fdata-sections"]
		if args.vaapi:
			hwaccels = [f"{codec}_vaapi" for codec in sorted(selected & VIDEO_CODECS)]
			flags.append("--enable-vaapi")

	if any(accel.startswith("av1_") for accel in hwaccels):
		# FFmpeg's native AV1 decoder provides hardware decoding; dav1d provides software decoding
		decoders.append("av1")

	flags.append("--enable-decoder=" + ",".join(decoders))
	if hwaccels:
		flags.append("--enable-hwaccel=" + ",".join(hwaccels))

	ff_run([ff_path(ffmpeg / "configure")] + flags)
	ff_run(["make", "-j" + jobs])
	ff_run(["make", "install"])

	if not all(p.is_file() for p in archives):
		raise RuntimeError("static SDK install did not produce all required libraries")

	info = ready.parent
	info.mkdir()
	for path in (ff_build / "config.h", ff_build / "config_components.h", ff_build / "ffbuild/config.mak"):
		shutil.copy2(path, info)
	if av1:
		shutil.copy2(dav1d / "COPYING", info / "LICENSE_DAV1D")
	shutil.copy2(ffmpeg / "LICENSE.md", info / "LICENSE_FFMPEG_COMPONENTS.md")
	ready.write_text(json.dumps({"codecs": codecs, "ffmpeg": FFMPEG, "dav1d": DAV1D if av1 else None, "configure": flags,
		"dav1d_options": dav_flags, "compiler": args.cc, "compiler_id": args.compiler_id,
		"system": args.system, "architecture": args.arch}, indent=2) + "\n", encoding="utf-8")
	shutil.rmtree(work)
	print(f"Built video SDK: {sdk}", flush=True)

if __name__ == "__main__":
	parser = argparse.ArgumentParser(description=__doc__)
	for name in ("cache", "cc", "compiler-id", "system", "arch", "cmake", "codecs"):
		parser.add_argument("--" + name, required=True)
	parser.add_argument("--vaapi", action="store_true")
	parser.add_argument("--deployment-target", default="")
	parser.add_argument("--sysroot", default="")
	build(parser.parse_args())
