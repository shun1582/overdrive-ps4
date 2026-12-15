#!/usr/bin/env python3
"""Read PS4 game folder names and publish a small snapshot to Overdrive."""
import ftplib
import io
import ipaddress
import re
from decimal import Decimal, InvalidOperation
from uuid import uuid4

def titles(ftp, folder):
    ftp.cwd(folder)
    lines = []
    ftp.retrlines('LIST', lines.append)
    return {match[1] for line in lines
            if (match := re.search(r'(?:^|[ /])(CUSA[0-9]{5})/?$', line.strip()))}

def storage(ftp):
    try:
        response = ftp.sendcmd('AVBL /user')
        match = re.fullmatch(r'2\d\d (\d+)(?: bytes)?', response, re.I)
        if match:
            return int(match[1])
    except ftplib.error_perm:
        pass
    while True:
        value = input('Free GB from PS4 Settings > Storage (Enter to skip): ').strip()
        if not value:
            return -1
        try:
            gb = Decimal(value.replace(',', '.'))
            if gb.is_finite() and 0 <= gb <= 100000:
                return int(gb * 1000000000)
        except InvalidOperation:
            pass
        print('Enter only the number of GB.')

def sync(ftp):
    games = titles(ftp, '/user/app')
    try:
        games.update(titles(ftp, '/mnt/ext0/user/app'))
    except ftplib.error_perm:
        print('External storage listing unavailable. Using internal storage.')
    if not games:
        raise ValueError('No CUSA game folders found. The previous snapshot was preserved.')
    free = storage(ftp)
    content = [f'OD1 {free} {len(games)}', *sorted(games), 'END', '']
    ftp.cwd('/data/overdrive-ps4')
    temp = 'library-' + uuid4().hex + '.tmp'
    payload = '\n'.join(content).encode('ascii')
    ftp.storbinary('STOR ' + temp, io.BytesIO(payload))
    ftp.rename(temp, 'library.txt')
    received = bytearray()
    def check(block):
        if len(received) + len(block) > len(payload):
            raise ValueError('Unexpected library file size. Check the FTP destination.')
        received.extend(block)
    ftp.retrbinary('RETR library.txt', check)
    if received != payload:
        raise ValueError('Library file verification failed. Please sync again.')
    print(f'Verified {len(games)} title IDs on the PS4. Open Installed and press L3 to refresh.')

if __name__ == '__main__':
    try:
        host = ipaddress.IPv4Address(input('PS4 local IP address: ').strip())
        if not host.is_private or host.is_loopback or host.is_unspecified:
            raise ValueError('Enter the local network address of your PS4.')
        port = int(input('FTP port used in Cyberduck [2121]: ').strip() or '2121')
        with ftplib.FTP(timeout=15) as ftp:
            ftp.connect(str(host), port)
            ftp.login()
            sync(ftp)
    except ftplib.all_errors + (ValueError, OverflowError) as exc:
        print('Sync failed:', exc)
        raise SystemExit(1)
