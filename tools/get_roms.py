"""Collect the required K2000 ROMs and optional RM-1/RM-2 expansions: python get_roms.py <research roms folder> [out folder]"""
import hashlib, pathlib, sys, zipfile, zlib

src = pathlib.Path(sys.argv[1])
out = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else pathlib.Path(__file__).parent.parent / "roms"


def path(pattern):
    found = list(src.glob(pattern))
    if len(found) != 1:
        sys.exit(f"{len(found)} files match {src / pattern}, need exactly 1")
    return found[0]


def one(pattern):
    return path(pattern).read_bytes()


def sample_rom(chip):
    """a sample ROM; its file name holds the sum of its bytes, as printed on the chip"""
    f = path(f"k2000/k2m{chip}_*")
    data = f.read_bytes()
    if len(data) != 1 << 20 or f"{sum(data) & 0xFFFF:04x}" != f.name.split("_")[1]:
        sys.exit(f"{f}: wrong size or checksum")
    return data


def interleave(hi, lo):
    image = bytearray(len(hi) + len(lo))
    image[0::2], image[1::2] = hi, lo
    return image


def check(name, image, md5):
    got = hashlib.md5(image).hexdigest()
    if not got.startswith(md5):
        sys.exit(f"{name}: MD5 is {got}, expected {md5}...")


def unzip(name, *members):
    if not (src / name).is_file():
        sys.exit(f"missing {src / name}")
    with zipfile.ZipFile(src / name) as z:
        return [z.read(m) for m in members]


eng_hi, eng_lo = unzip("Kurzweil_K2000_v1.0_Calvin.zip", "V1.0_HI.BIN", "V1.0_LO.BIN")
eng387_hi, eng387_lo = unzip("Kurzweil K2000 v3.87C (Calvin) OS Firmware ROMs.zip", "Kurzweil-Engine-387C-HI.dat", "Kurzweil-Engine-387C-LO.dat")
(fx,) = unzip("Kurzweil-K2000-v3.54-_Janis_-OS-Audio-extra.zip", "KurzweilK2000/K2audio,v,4.BIN")
su6_hi, su6_lo = unzip("Kurzweil-K2000-v3.54-_Janis_-OS-Audio-extra.zip", "KurzweilK2000/K2VPhi,v,6,0.BIN", "KurzweilK2000/K2VPlo,v,6,0.BIN")
eng354j_hi, eng354j_lo = unzip("Kurzweil-K2000-v3.54-_Janis_-OS-Audio-extra.zip", "KurzweilK2000/K2Jhi,v,3,54.BIN", "KurzweilK2000/K2Jlo,v,3,54.BIN")
su_hi, su_lo = one("k2000/*su_hi*v12ts*"), one("k2000/*su_lo*v12ts*")
font = one("lm24014w_0101.bin")
check("engine ROM", interleave(eng_hi, eng_lo), "a74c772b")
check("v3.87C engine ROM", interleave(eng387_hi, eng387_lo), "e12566f7")
check("setup ROM", interleave(su_hi, su_lo), "25c69a33")
check("setup ROM v6.0", interleave(su6_hi, su6_lo), "feba37e4")
check("v3.54J engine ROM", interleave(eng354j_hi, eng354j_lo), "af63118b")
check("effects ROM", fx, "ff58bb86")
if len(font) != 1024:
    sys.exit("lm24014w_0101.bin is not 1024 bytes")

files = {"eng_hi": eng_hi, "eng_lo": eng_lo, "eng387_hi": eng387_hi, "eng387_lo": eng387_lo, "su_hi": su_hi, "su_lo": su_lo, "su6_hi": su6_hi, "su6_lo": su6_lo, "eng354j_hi": eng354j_hi, "eng354j_lo": eng354j_lo, "lcd_font": font, "fx": fx}
files.update({f"pcm{c}": sample_rom(c) for c in ("1h", "1l", "2h", "2l", "3h", "3l", "4h", "4l")})

if (src / "Kurzweil K2VX Setup V5.zip").is_file():  # the setup ROM for both expansions
    files["suvx_hi"], files["suvx_lo"] = unzip("Kurzweil K2VX Setup V5.zip", "K2VX SETUP HI V 5.00 676D.BIN", "K2VX SETUP LO V 5.00 5E13.BIN")
    check("setup ROM K2VX v5", interleave(files["suvx_hi"], files["suvx_lo"]), "4480e0b6")
if (src / "Kurzweil K2000 (v3.87J) OS Firmware ROMs.zip").is_file():  # OS v3.87J, for the Janis sample chip
    files["eng387j_hi"], files["eng387j_lo"] = unzip("Kurzweil K2000 (v3.87J) OS Firmware ROMs.zip",
                                                     "Kurzweil K2000 V3.87J (English) - High.bin", "Kurzweil K2000 V3.87J (English) - Low.bin")
    check("v3.87J engine ROM", interleave(files["eng387j_hi"], files["eng387j_lo"]), "ab658571")
if list(src.glob("k2000/*eng_hi__v2.0j*")):  # OS v2.08J (labelled V2.0J), for the Janis sample chip
    files["eng208j_hi"], files["eng208j_lo"] = one("k2000/*eng_hi__v2.0j*"), one("k2000/*eng_lo__v2.0j*")
    check("v2.08J engine ROM", interleave(files["eng208j_hi"], files["eng208j_lo"]), "0e0419f5")
for eng, zip_name, hi, lo, md5 in (  # other OS versions
        ("eng354c", "Kurzweil K2000 v3.54C (Calvin) OS Firmware ROMs.zip", "Kurzweil K2000 v3.54C (Calvin) OS Firmware ROMs/Kurzweil-Engine-354C-B853-HI.dat",
         "Kurzweil K2000 v3.54C (Calvin) OS Firmware ROMs/Kurzweil-Engine-354C-29ED-LO.dat", "98aff193"),
        ("eng301j", "Kurzweil k2000 OS V3.01J.zip", "KURZWEIL/K2000J Eng Hi U6 - V3.01J check# 26FE - 822026J (c) 1994 YCA.bin",
         "KURZWEIL/K2000J Eng Lo U3 - V3.01J check# 9491 - 822027J (c) 1994 YCA.bin", "8411c472"),
        ("eng207c", "Kurzweil K2000 v2.07C (Calvin) OS Firmware ROMs.zip", "k2eng_c_207_h.bin", "k2eng_c_207_l.bin", "ed742fe1"),
        ("eng207j", "Kurzweil K2000 v2.07J OS Firmware ROMs.zip", "K2JR_ENG_HI_V2.07J.bin", "K2JR_ENG_LO_V2.07J.bin", "3e4ab634")):
    if (src / zip_name).is_file():
        files[eng + "_hi"], files[eng + "_lo"] = unzip(zip_name, hi, lo)
        check(eng, interleave(files[eng + "_hi"], files[eng + "_lo"]), md5)
if (src / "Kurzweil k2000 OS V3.01J.zip").is_file():  # the setup ROM for RM-1
    files["su1_hi"], files["su1_lo"] = unzip("Kurzweil k2000 OS V3.01J.zip", "KURZWEIL/ROM 1 - SETUP HI - 241A V1.0.bin", "KURZWEIL/ROM 1 - SETUP LO - 6989 V1.0.bin")

for version, md5 in (("3", "8618961384f9782784aa7701fb250381"), ("4", "91c4447e5a0c5618590d63ab3812869a")):  # for RM-2, and for both
    if list(src.glob(f"k2000/K2000_Setup_V{version}.00_*")):
        hi, lo = (one(f"k2000/K2000_Setup_V{version}.00_*_{half}_*") for half in ("HI", "LO"))
        check(f"setup ROM v{version}.0", interleave(hi, lo), md5)
        files[f"su{version}_hi"], files[f"su{version}_lo"] = hi, lo

# Optional 2003 RM-1/RM-2 expansion chips. They are 16-bit word-mode ROMs;
# keep each chip's byte order intact. A partially present module is an error.
expansions = {
    "rm1": [
        ("k2xxrom1-1__830114-01n__2003kurzweil__0402.u1", 0x39B55C26),
        ("k2xxrom1-2__830115-01n__2003kurzweil__0402.u2", 0xFBA51423),
        ("k2xxrom1-3__830116-01n__2003kurzweil__0402.u3", 0x4EFEDF7F),
        ("k2xxrom1-4__830117-01n__2003kurzweil__0402.u4", 0x4B83D510),
    ],
    "rm2": [
        ("k2xxrom2-1__830146-01n__2003kurzweil__0402.u1", 0x03628775),
        ("k2xxrom2-2__830147-01n__2003kurzweil__0402.u2", 0x7B81C227),
        ("k2xxrom2-3__830148-01n__2003kurzweil__0403.u3", 0x62AF1BA7),
        ("k2xxrom2-4__830134-01n__2003kurzweil__0402.u4", 0x11F3DFB6),
    ],
}
for module, chips in expansions.items():
    matches = [list(src.rglob(filename)) for filename, _ in chips]
    present = [bool(found) for found in matches]
    if not any(present):
        continue
    if not all(present) or any(len(found) != 1 for found in matches):
        sys.exit(f"{module.upper()} must have exactly one copy of each of its four ROM chips")
    for index, ((filename, expected_crc), found) in enumerate(zip(chips, matches), 1):
        data = found[0].read_bytes()
        crc = zlib.crc32(data) & 0xFFFFFFFF
        if len(data) != 0x200000 or crc != expected_crc:
            sys.exit(f"{found[0]}: wrong size or CRC32 (got {len(data)} bytes, {crc:08x})")
        files[f"{module}_{index}"] = data

out.mkdir(parents=True, exist_ok=True)
for name, data in files.items():
    (out / f"{name}.bin").write_bytes(data)
    print(f"{name}.bin {len(data)}")
