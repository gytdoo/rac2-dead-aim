#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""What OpenRAC's mod index will say of the mod's libraries, before a tag is pushed.

    python3 tools/check_imports.py [--labels "loads code at run time,..."] ARCHIVE.zip|FOLDER|LIBRARY ...

The index (OpenRAC/openrac-mods) reads the import table and the strings of every library of a
release's <id>-<version>-<platform>.zip and HOLDS the version (hidden until a maintainer answers)
for an import of four groups, for any of a few strings, and for a library it cannot read; other
groups only label it. Dead Aim 0.3.0 was held that way, for an import its SDL brought along.

This applies the same rules to every ELF, PE and Mach-O file given, on any system, without running
anything: the lists and the readers are those of the index's tools/binary_scan.py and
tools/trust.py (OpenRAC/openrac-mods, GPL-3.0-or-later) as of 2026-12-03; copy them again when
they change. Exit 1: a finding that holds, a label not in --labels (when given), or an archive
with no library. The standard library only.
"""
import argparse
import re
import struct
import sys
import zipfile
from pathlib import Path

# Matched on the whole name, or the name with A or W after it; a pattern ending in * on the start.
HOLDS = {
    "reads saved secrets": [
        "CryptUnprotectData", "CredRead*", "CredEnumerate*", "SecItemCopyMatching",
        "SecKeychainFindGenericPassword", "secret_password_lookup*"],
    "reaches other processes": [
        "OpenProcess", "ReadProcessMemory", "WriteProcessMemory", "CreateRemoteThread*",
        "NtWriteVirtualMemory", "ptrace", "process_vm_readv", "process_vm_writev", "task_for_pid",
        "mach_vm_write", "SetThreadContext"],
    "watches the keyboard or screen": [
        "SetWindowsHookEx*", "GetAsyncKeyState", "GetKeyboardState", "RegisterRawInputDevices",
        "BitBlt", "GetDC", "CGWindowListCreateImage", "CGEventTapCreate", "XQueryKeymap"],
    "changes system settings": [
        "RegSetValue*", "RegCreateKey*", "RegDeleteKey*", "RegDeleteValue*", "SHSetValue*",
        "CreateService*", "ChangeServiceConfig*", "SetFileAttributes*"],
}
LABELS = {
    "network": [
        "socket", "connect", "bind", "listen", "accept", "send", "sendto", "recv", "recvfrom",
        "getaddrinfo", "gethostbyname", "WSAStartup", "WSASocket*", "WSAConnect", "InternetOpen*",
        "InternetConnect*", "InternetOpenUrl*", "HttpOpenRequest*", "HttpSendRequest*", "WinHttp*",
        "URLDownloadToFile*", "URLOpenStream*", "curl_easy_*", "SDLNet_*", "CFSocket*", "CFStream*",
        "nw_*", "NSURLSession*"],
    "starts programs": [
        "system", "popen", "_popen", "execl", "execle", "execlp", "execv", "execve", "execvp", "execvpe",
        "fork", "vfork", "posix_spawn", "posix_spawnp", "CreateProcess*", "CreateProcessAsUser*",
        "ShellExecute*", "WinExec", "_wsystem", "_spawn*", "_wspawn*", "NSTask*"],
    "loads code at run time": [
        "dlopen", "dlsym", "LoadLibrary*", "LoadLibraryEx*", "GetProcAddress", "LdrLoadDll",
        "NSCreateObjectFileImageFromMemory", "NSLinkModule"],
    "makes memory executable": [
        "mprotect", "VirtualProtect", "VirtualProtectEx", "VirtualAlloc", "VirtualAllocEx", "mmap"],
    "reads the clipboard": ["OpenClipboard", "GetClipboardData", "SDL_GetClipboardText"],
}
NETWORK_LIBRARIES = {"ws2_32.dll", "wsock32.dll", "wininet.dll", "winhttp.dll", "urlmon.dll",
                     "libcurl.so", "libcurl.so.4", "libcurl.dll", "libssl.so", "libssl.so.3"}
# Anywhere in a library, in a run of six or more printable characters (ASCII or UTF-16): held.
TELLING = re.compile(
    rb"(cmd\.exe|powershell|/bin/sh|/bin/bash|\\AppData\\|Login Data|Local State|"
    rb"discord(?:app)?\.com/api|api\.telegram\.org|pastebin\.com|\.onion\b|wallet\.dat|"
    rb"\.ssh/|id_rsa|keychain|stratum\+tcp)", re.IGNORECASE)
ASCII_RUN = re.compile(rb"[\x20-\x7e]{6,}")
UTF16_RUN = re.compile(rb"(?:[\x20-\x7e]\x00){6,}")


class Unreadable(Exception):
    pass


def cstr(data, at):
    end = data.find(b"\0", at)
    return data[at:end if end >= 0 else len(data)].decode("utf-8", "replace")


def elf_imports(data):
    """(needed libraries, undefined dynamic symbols) of a 64-bit little-endian ELF."""
    if data[4] != 2 or data[5] != 1:
        raise Unreadable("an ELF that is not 64-bit little-endian")
    shoff, = struct.unpack_from("<Q", data, 0x28)
    shentsize, shnum = struct.unpack_from("<HH", data, 0x3A)
    sections = [struct.unpack_from("<IIQQQQIIQQ", data, shoff + i * shentsize) for i in range(shnum)]
    symbols, needed = set(), []
    for _name, kind, _flags, _addr, off, size, link, _info, _align, entsize in sections:
        if kind == 11 and entsize:  # SHT_DYNSYM
            strtab = sections[link][4]
            for k in range(1, size // entsize):
                st_name, _i, _o, st_shndx = struct.unpack_from("<IBBH", data, off + k * entsize)
                if st_shndx == 0 and st_name:
                    symbols.add(cstr(data, strtab + st_name).split("@")[0])
        if kind == 6 and entsize:  # SHT_DYNAMIC
            strtab = sections[link][4]
            for k in range(size // entsize):
                tag, val = struct.unpack_from("<qQ", data, off + k * entsize)
                if tag == 1:  # DT_NEEDED
                    needed.append(cstr(data, strtab + val))
                if tag == 0:
                    break
    if not any(sh[1] == 11 for sh in sections):
        raise Unreadable("an ELF without a .dynsym section")
    return needed, sorted(symbols)


def pe_imports(data):
    """(imported DLLs, functions imported by name) of a PE32+, delay-loaded imports too."""
    pe, = struct.unpack_from("<I", data, 0x3C)
    if data[pe:pe + 4] != b"PE\0\0":
        raise Unreadable("not a PE file")
    nsections, = struct.unpack_from("<H", data, pe + 6)
    opt_size, = struct.unpack_from("<H", data, pe + 20)
    opt = pe + 24
    if struct.unpack_from("<H", data, opt)[0] != 0x20B:
        raise Unreadable("a PE that is not 64-bit")
    dirs = opt + 112
    sections = [struct.unpack_from("<IIII", data, opt + opt_size + i * 40 + 8) for i in range(nsections)]

    def at(rva):
        for vsize, vaddr, rawsize, rawptr in sections:
            if vaddr <= rva < vaddr + max(vsize, rawsize):
                return rawptr + rva - vaddr
        raise Unreadable("an address outside the file")

    dlls, funcs = [], set()

    def thunks(rva):
        p = at(rva)
        while True:
            v, = struct.unpack_from("<Q", data, p)
            if v == 0:
                return
            if not v >> 63:  # (by name, not by number)
                funcs.add(cstr(data, at(v & 0x7FFFFFFF) + 2))
            p += 8

    imp_rva, _ = struct.unpack_from("<II", data, dirs + 8)
    if imp_rva:
        p = at(imp_rva)
        while True:
            ilt, _t, _f, name, iat = struct.unpack_from("<IIIII", data, p)
            if name == 0:
                break
            dlls.append(cstr(data, at(name)))
            thunks(ilt or iat)
            p += 20
    delay_rva, _ = struct.unpack_from("<II", data, dirs + 13 * 8)
    if delay_rva:
        p = at(delay_rva)
        while True:
            _attr, name, _h, _iat, int_rva = struct.unpack_from("<IIIII", data, p)
            if name == 0:
                break
            dlls.append(cstr(data, at(name)))
            thunks(int_rva)
            p += 32
    return dlls, sorted(funcs)


def macho_imports(data, inner=False):
    """(linked dylibs, undefined symbols) of a 64-bit Mach-O, or of each slice of a universal one."""
    magic, = struct.unpack_from(">I", data, 0)
    if magic in (0xCAFEBABE, 0xCAFEBABF):
        if inner:
            raise Unreadable("a universal Mach-O inside another")
        count, = struct.unpack_from(">I", data, 4)
        libs, syms = [], set()
        for i in range(count):
            if magic == 0xCAFEBABE:
                _c, _s, off, size, _a = struct.unpack_from(">IIIII", data, 8 + i * 20)
            else:
                _c, _s, off, size, _a, _r = struct.unpack_from(">IIQQII", data, 8 + i * 32)
            l, s = macho_imports(data[off:off + size], True)
            libs += [x for x in l if x not in libs]
            syms |= set(s)
        return libs, sorted(syms)
    if struct.unpack_from("<I", data, 0)[0] != 0xFEEDFACF:
        raise Unreadable("a Mach-O that is not 64-bit")
    ncmds, = struct.unpack_from("<I", data, 16)
    p, libs, syms = 32, [], set()
    for _ in range(ncmds):
        cmd, size = struct.unpack_from("<II", data, p)
        if size < 8:
            raise Unreadable("a load command of no size")
        if cmd in (0xC, 0x80000018, 0x18, 0x8000001F):  # the dylibs it loads
            off, = struct.unpack_from("<I", data, p + 8)
            libs.append(cstr(data, p + off))
        if cmd == 0x2:  # LC_SYMTAB
            symoff, nsyms, stroff, _ = struct.unpack_from("<IIII", data, p + 8)
            for k in range(nsyms):
                strx, ntype, _sect, _desc, _value = struct.unpack_from("<IBBHQ", data, symoff + k * 16)
                if ntype & 0x01 and (ntype & 0x0E) == 0 and strx:  # external, undefined
                    name = cstr(data, stroff + strx)
                    syms.add(name[1:] if name.startswith("_") else name)
        p += size
    return libs, sorted(syms)


def kind_of(head):
    if head[:4] == b"\x7fELF":
        return elf_imports
    if head[:2] == b"MZ":
        return pe_imports
    if head[:4] in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xca\xfe\xba\xbf"):
        return macho_imports
    return None


def matches(symbol, pattern):
    if pattern.endswith("*"):
        return symbol.startswith(pattern[:-1])
    return symbol in (pattern, pattern + "A", pattern + "W")


def scan(data, reader):
    """(holds, labels) of one library: {group or reason: [what]}."""
    holds, labels = {}, {}
    try:
        libs, syms = reader(data)
    except (Unreadable, struct.error, IndexError, ValueError, KeyError, RecursionError) as e:
        holds["a file cannot be read"] = [str(e) or "a broken header"]
        libs, syms = [], []
    for out, groups in ((holds, HOLDS), (labels, LABELS)):
        for group, patterns in groups.items():
            hit = sorted(s for s in syms if any(matches(s, p) for p in patterns))
            if hit:
                out[group] = hit
    nets = sorted(f"[{l}]" for l in libs if l.lower() in NETWORK_LIBRARIES)
    if nets:
        labels["network"] = sorted(set(labels.get("network", [])) | set(nets))
    for text in (b"\n".join(ASCII_RUN.findall(data)), b"\n".join(m[::2] for m in UTF16_RUN.findall(data))):
        for m in TELLING.findall(text):
            holds.setdefault("mentions " + m.decode("ascii", "replace").lower(), []).append("a string")
    return holds, labels


def files_of(path):
    """(name, bytes) of every file of an archive, a folder, or the file itself."""
    if path.is_dir():
        for p in sorted(path.rglob("*")):
            if p.is_file():
                yield p.relative_to(path).as_posix(), p.read_bytes()
    elif zipfile.is_zipfile(path):
        with zipfile.ZipFile(path) as z:
            for info in z.infolist():
                if not info.is_dir():
                    yield info.filename, z.read(info)
    else:
        yield path.name, path.read_bytes()


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("inputs", nargs="+", type=Path, help="release archives, a package folder, or libraries")
    ap.add_argument("--labels", help="the only label groups expected, comma-separated: another is an error")
    a = ap.parse_args(argv)
    allowed = None if a.labels is None else {x.strip() for x in a.labels.split(",") if x.strip()}
    bad = 0
    for path in a.inputs:
        found = 0
        for name, data in files_of(path):
            reader = kind_of(data[:4])
            if reader is None:
                continue
            found += 1
            holds, labels = scan(data, reader)
            where = f"{path.name}: {name}" if name != path.name else name
            for group, what in holds.items():
                print(f"::error::{where}: the index would HOLD this: {group} ({', '.join(sorted(set(what)))})")
                bad += 1
            for group, what in labels.items():
                if allowed is not None and group not in allowed:
                    print(f"::error::{where}: a label not expected: {group} ({', '.join(what)})")
                    bad += 1
                else:
                    print(f"{where}: label: {group} ({', '.join(what)})")
            if not holds and not labels:
                print(f"{where}: nothing beyond the game")
        if not found:
            print(f"::error::{path}: no library in it")
            bad += 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
