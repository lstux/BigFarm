# Script PlatformIO (pre:) : fabrique cert/x509_crt_bundle.bin, les certificats racine de Mozilla
# (paquet certifi, fourni avec PlatformIO) au format attendu par WiFiClientSecure::setCACertBundle().
# Sert à télécharger les mises à jour depuis le site du projet en HTTPS. Le fichier n'est pas versionné.
#
# Format (celui de gen_crt_bundle.py d'arduino-esp32 2.0) : nombre de certificats sur 2 octets, puis pour
# chacun : longueur du nom, longueur de la clé (2 octets chacune), nom du sujet (DER), clé publique (DER).
# Triés par nom : la recherche dans le firmware est dichotomique.
import base64
import os
import re
import struct
import sys


def tlv(data, pos):
    """Élément DER à pos : (fin de l'en-tête, fin de l'élément)."""
    length = data[pos + 1]
    start = pos + 2
    if length & 0x80:
        count = length & 0x7F
        length = int.from_bytes(data[start:start + count], "big")
        start += count
    return start, start + length


def subject_and_key(der):
    _, cert_end = tlv(der, 0)
    tbs_start, tbs_end = tlv(der, tlv(der, 0)[0])
    pos = tbs_start
    fields = []
    while pos < tbs_end:
        _, end = tlv(der, pos)
        fields.append((pos, end))
        pos = end
    if der[fields[0][0]] == 0xA0:  # version explicite
        fields = fields[1:]
    subject = fields[4]  # numéro de série, algorithme, émetteur, validité, sujet, clé
    key = fields[5]
    return der[subject[0]:subject[1]], der[key[0]:key[1]]


def bundle(pem_text):
    certs = []
    for block in re.findall(r"-----BEGIN CERTIFICATE-----(.+?)-----END CERTIFICATE-----", pem_text, re.S):
        certs.append(subject_and_key(base64.b64decode("".join(block.split()))))
    certs.sort(key=lambda c: c[0])
    out = struct.pack(">H", len(certs))
    for name, key in certs:
        out += struct.pack(">HH", len(name), len(key)) + name + key
    return out, len(certs)


def make(project_dir, pem_path):
    target = os.path.join(project_dir, "cert", "x509_crt_bundle.bin")
    with open(pem_path, encoding="utf-8") as f:
        data, count = bundle(f.read())
    os.makedirs(os.path.dirname(target), exist_ok=True)
    old = open(target, "rb").read() if os.path.exists(target) else b""
    if old != data:
        with open(target, "wb") as f:
            f.write(data)
    print("Certificats racine : %d (%d octets) dans cert/x509_crt_bundle.bin" % (count, len(data)))


try:
    Import("env")  # noqa: F821 (fourni par PlatformIO)
    import certifi

    make(env.subst("$PROJECT_DIR"), certifi.where())  # noqa: F821
except NameError:  # hors PlatformIO : crt_bundle.py <dossier du projet> <fichier.pem>
    if __name__ == "__main__":
        make(sys.argv[1], sys.argv[2])
