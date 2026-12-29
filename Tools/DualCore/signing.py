"""Podpis aktualizacji: RSA-3072 + SHA-256 (PKCS#1 v1.5), tylko biblioteka standardowa.

Klucz publiczny lezy na komputerze wlasciciela, poza repo. Prywatny trafia od razu do chronionego srodowiska GitHuba
i nie jest nigdzie zapisywany. Zmiana kodu w repo nie wystarczy wiec, zeby cos sie zainstalowalo.
"""
import hashlib
import secrets

PREFIX = bytes.fromhex("3031300d060960864801650304020105000420")
E = 65537


def _padded(data, size):
    tail = PREFIX + hashlib.sha256(data).digest()
    return int.from_bytes(b"\0\1" + b"\xff" * (size - len(tail) - 3) + b"\0" + tail, "big")


def verify(data, signature, n):
    size = (n.bit_length() + 7) // 8
    if n.bit_length() < 3000 or len(signature) != size:
        return False
    s = int.from_bytes(signature, "big")
    return s < n and pow(s, E, n) == _padded(data, size)


def sign(data, n, d):
    size = (n.bit_length() + 7) // 8
    return pow(_padded(data, size), d, n).to_bytes(size, "big")


def _prime(bits):
    small = [p for p in range(3, 2000, 2) if all(p % q for q in range(3, int(p ** 0.5) + 1, 2))]
    while True:
        p = secrets.randbits(bits) | (3 << (bits - 2)) | 1
        if any(p % q == 0 for q in small) or p % E == 1:
            continue
        r, s = p - 1, 0
        while r % 2 == 0:
            r, s = r // 2, s + 1
        for _ in range(40):
            x = pow(secrets.randbelow(p - 3) + 2, r, p)
            if x in (1, p - 1):
                continue
            for _ in range(s - 1):
                x = x * x % p
                if x == p - 1:
                    break
            else:
                break
        else:
            return p


def new_key(bits=3072):
    """(n, d)"""
    while True:
        p, q = _prime(bits // 2), _prime(bits // 2)
        if abs(p - q).bit_length() > bits // 2 - 100 and (p * q).bit_length() == bits:
            return p * q, pow(E, -1, (p - 1) * (q - 1))
