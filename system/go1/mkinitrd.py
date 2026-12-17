#!/usr/bin/env python3
"""Сборка initramfs CuberZ: init-скрипт + busybox + musl + отобранные модули ядра."""
import gzip
import os
import shutil
import subprocess
import sys

BUILD = os.environ.get("BUILD_DIR", os.path.dirname(os.path.abspath(__file__)))
SRC_MODS = os.path.join(BUILD, "modl/7.3.9-0-lts")
ROOTFS = os.path.join(BUILD, "rootfs")
OUT = os.path.join(BUILD, "initrd")

WANT = """loop squashfs overlay isofs udf nls_iso8859_1 nls_utf8 nls_cp437 ext4 jbd2 mbcache crc16 af_packet
vfat fat cdrom sr_mod sd_mod libata ata_piix ata_generic ahci
virtio_pci virtio_blk virtio_scsi virtio_gpu bochs qxl vmwgfx evdev psmouse
usbhid hid_generic usb_storage uas xhci_pci xhci_hcd ehci_pci ehci_hcd uhci_hcd ohci_pci
e1000 e1000e r8169 virtio_net 8139cp vmxnet3 pcnet32 nvme nvme_core
virtio_rng virtio_console virtio_balloon serio_raw xhci_pci_renesas""".split()

SYMLINKS = ("sh", "mount", "umount", "mkdir", "rmdir", "sleep", "modprobe", "insmod", "rmmod", "lsmod",
            "switch_root", "dmesg", "cat", "ls", "echo", "poweroff", "reboot", "sync", "losetup",
            "wget", "gunzip", "gzip", "dd", "findfs", "blkid", "fdisk", "ifconfig", "ip", "route",
            "udhcpc", "cut", "head", "tail", "tr", "grep", "sed", "awk", "chmod", "cp", "mv", "rm",
            "df", "free", "uname", "ps", "kill", "wc", "sort", "tee", "printf", "test", "[", "true",
            "false", "sha256sum", "stat", "date", "id", "hostname", "unzip", "printf")


def main(init_file, out_cpio):
    deps = {}
    names = {}
    for line in open(os.path.join(SRC_MODS, "modules.dep"), encoding="utf-8", errors="replace"):
        if ":" not in line:
            continue
        mod, rest = line.split(":", 1)
        mod = mod.strip()
        deps[mod] = rest.split()
        bn = os.path.basename(mod)
        if bn.endswith(".gz"):
            bn = bn[:-3]
        nm = bn[:-3].replace("-", "_")
        names[nm] = mod
    sel = set()
    stack = [names[w] for w in WANT if w in names]
    missing = [w for w in WANT if w not in names]
    while stack:
        m = stack.pop()
        if m in sel or m not in deps:
            continue
        sel.add(m)
        stack.extend(deps[m])
    print("modules selected:", len(sel), "missing:", missing)

    if os.path.exists(OUT):
        shutil.rmtree(OUT)
    for d in ("bin", "sbin", "lib", "proc", "sys", "dev", "etc", "mnt", "media", "root", "tmp"):
        os.makedirs(os.path.join(OUT, d), exist_ok=True)

    shutil.copy2(os.path.join(ROOTFS, "bin/busybox"), os.path.join(OUT, "bin/busybox"))
    os.chmod(os.path.join(OUT, "bin/busybox"), 0o755)
    shutil.copy2(os.path.join(ROOTFS, "lib/ld-musl-x86_64.so.1"), os.path.join(OUT, "lib/ld-musl-x86_64.so.1"))
    for a in SYMLINKS:
        p = os.path.join(OUT, "bin", a)
        if not os.path.lexists(p):
            os.symlink("busybox", p)
    shutil.copy2(os.path.join(BUILD, init_file), os.path.join(OUT, "init"))
    os.chmod(os.path.join(OUT, "init"), 0o755)

    # CA-сертификаты для HTTPS (wget https)
    cert = os.path.join(ROOTFS, "etc/ssl/certs/ca-certificates.crt")
    if os.path.exists(cert):
        os.makedirs(os.path.join(OUT, "etc/ssl/certs"), exist_ok=True)
        shutil.copy2(cert, os.path.join(OUT, "etc/ssl/certs/ca-certificates.crt"))

    md = os.path.join(OUT, "lib/modules/7.3.9-0-lts")
    for m in sel:
        s = os.path.join(SRC_MODS, m)
        if m.endswith(".gz"):
            d = os.path.join(md, m[:-3])
            os.makedirs(os.path.dirname(d), exist_ok=True)
            with gzip.open(s, "rb") as fi, open(d, "wb") as fo:
                shutil.copyfileobj(fi, fo)
        else:
            d = os.path.join(md, m)
            os.makedirs(os.path.dirname(d), exist_ok=True)
            shutil.copyfile(s, d)

    # depmod через busybox chroot в rootfs
    tmp = os.path.join(ROOTFS, "tmp/trimmods")
    if os.path.exists(tmp):
        shutil.rmtree(tmp)
    os.makedirs(os.path.join(tmp, "lib/modules"))
    subprocess.run(["cp", "-a", md, os.path.join(tmp, "lib/modules/")], check=True)
    subprocess.run(["chroot", ROOTFS, "/bin/busybox", "depmod", "-b", "/tmp/trimmods", "7.3.9-0-lts"],
                   check=False, capture_output=True)
    for f in os.listdir(os.path.join(tmp, "lib/modules/7.3.9-0-lts")):
        if f.startswith("modules."):
            shutil.copyfile(os.path.join(tmp, "lib/modules/7.3.9-0-lts", f),
                            os.path.join(md, f))
    shutil.rmtree(tmp)

    with open(out_cpio, "wb") as f:
        p1 = subprocess.Popen(["find", ".", "-print0"], cwd=OUT, stdout=subprocess.PIPE)
        p2 = subprocess.Popen(["cpio", "-o", "-H", "newc", "--null", "--quiet"], cwd=OUT,
                              stdin=p1.stdout, stdout=subprocess.PIPE)
        p3 = subprocess.Popen(["gzip", "-1"], stdin=p2.stdout, stdout=f)
        p3.wait()
    print("wrote", out_cpio, os.path.getsize(out_cpio) // 1024, "KiB")


if __name__ == "__main__":
    main(sys.argv[1], sys.argv[2])
