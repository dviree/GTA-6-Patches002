#!/usr/bin/env python3
"""Sends the latest VIREE_VI.elf to a PS5 and replaces our old ELF files there.
Usage: python3 send_to_ps5.py <PS5 IP> [-y]    (-y: replace without asking)
Needs an FTP server (port 2121) and an ELF loader (port 9021) on the PS5. Close the game first."""
import ftplib, hashlib, io, json, re, socket, sys, urllib.request
if len(sys.argv) < 2: raise SystemExit(__doc__)
IP, FTP, LOADER = sys.argv[1], 2121, 9021
CATALOG = "https://raw.githubusercontent.com/dviree/VIREE-VI/main/repo.json"
OLD = re.compile(r"(GTAVI_XML_Patch.*|VIREE_VI.*test.*)\.elf$", re.I)

new = json.load(urllib.request.urlopen(CATALOG, timeout=30))["payloads"][0]
VER = new["version"]
elf = urllib.request.urlopen(new["url"], timeout=60).read()
if hashlib.sha256(elf).hexdigest() != new["checksum"]:
    raise SystemExit("FEL: nedladdningen stämmer inte. Inget ändrat.")
print("Hämtad: VIREE_VI.elf", VER, len(elf), "byte")

f = ftplib.FTP(); f.connect(IP, FTP, timeout=20); f.login()
found = []
def scan(d, depth):
    rows = []
    try: f.cwd(d); f.retrlines("LIST", rows.append)
    except ftplib.error_perm: return
    for r in rows:
        p = r.split(None, 8)
        if len(p) < 9 or p[8] in (".", ".."): continue
        path = d.rstrip("/") + "/" + p[8]
        if r[0] == "d":
            if depth and p[8] not in ("radio", "covers"): scan(path, depth - 1)
        elif r[0] == "-" and OLD.match(p[8]): found.append(path)
scan("/data", 4)
for u in range(8): scan("/mnt/usb%d" % u, 2)

print("Gamla filer:", *(found or ["inga hittades"]), sep="\n  ")
if found and ("j" if "-y" in sys.argv else input("Byt ut dem mot %s? (j/n) " % VER)).strip().lower() == "j":
    for d in sorted({p.rsplit("/", 1)[0] for p in found}):
        f.cwd(d); f.storbinary("STOR VIREE_VI.elf", io.BytesIO(elf))
        back = io.BytesIO(); f.retrbinary("RETR VIREE_VI.elf", back.write)
        if back.getvalue() != elf: raise SystemExit("FEL: kopian i %s är trasig. Inget borttaget där." % d)
        print("Ny:", d + "/VIREE_VI.elf")
        for p in found:
            if p.rsplit("/", 1)[0] == d: f.delete(p); print("Borttagen:", p)
f.quit()
try:
    with socket.create_connection((IP, LOADER), 15) as s: s.sendall(elf)
except OSError as e:
    raise SystemExit("FEL: ELF-laddaren på port %d svarar inte (%s). Starta VIREE_VI.elf från Payload Manager." % (LOADER, e))
print("Skickad till PS5. Vänta på notisen VIREE VI", VER)
