"""One-use loopback keyboard for Overdrive on a PS4. No request logging."""
import hashlib, ipaddress, os, re, secrets, socket, webbrowser
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from urllib.parse import parse_qs
from nacl.bindings import crypto_aead_xchacha20poly1305_ietf_encrypt

def packet(code, email, password):
    code = re.sub(r'[ -]', '', code.upper())
    if not re.fullmatch('[A-HJ-NP-Z2-9]{20}', code):
        raise ValueError('Check the four groups of five characters on your TV.')
    em, pw = email.strip().encode(), password.encode()
    if b'@' not in em or not pw or len(em)>254 or len(pw)>256 or b'\0' in em+pw:
        raise ValueError('Check your email and password. Each field supports up to 254 bytes.')
    key = hashlib.blake2b(code.encode(),digest_size=32).digest()
    nonce = os.urandom(24)
    return nonce + crypto_aead_xchacha20poly1305_ietf_encrypt(
        em.ljust(255,b'\0')+pw.ljust(257,b'\0'),b'OD23',nonce,key)

def target(address):
    host, _, port = address.strip().partition(':')
    try:
        ip = ipaddress.IPv4Address(host)
        if port in ('','9842') and any(ip in ipaddress.ip_network(net) for net in
                ['192.168.0.0/16','10.0.0.0/8','172.16.0.0/12']):
            return str(ip),9842
    except ValueError:
        pass
    raise ValueError('Use the private IPv4 address and port 9842 shown on your TV.')

class Page(BaseHTTPRequestHandler):
    def log_message(self,*args):
        pass
    def valid(self):
        return self.headers.get('Host')==self.server.host and self.path==self.server.route
    def show(self,error='',sent=False):
        import html
        page = Path(__file__).with_name('index.html').read_text(encoding='utf-8')
        data = page.replace('<!--ERROR_TEXT-->',html.escape(error)).replace('class="ready"','class="done"' if sent else 'class="ready"').encode()
        self.send_response(200)
        self.send_header('Cache-Control','no-store')
        self.send_header('Referrer-Policy','no-referrer')
        self.send_header('Content-Security-Policy',"default-src 'none'; style-src 'unsafe-inline'; form-action 'self'; frame-ancestors 'none'; base-uri 'none'")
        self.send_header('Content-Type','text/html; charset=utf-8')
        self.send_header('Content-Length',str(len(data)))
        self.end_headers()
        self.wfile.write(data)
    def do_GET(self):
        if not self.valid():return self.send_error(404)
        self.show()
    def do_POST(self):
        if not self.valid() or self.headers.get('Origin')!='http://'+self.server.host:
            return self.send_error(403)
        try:
            n=int(self.headers.get('Content-Length','0'))
            if not 0<n<=4096:return self.send_error(413)
            f=parse_qs(self.rfile.read(n).decode('ascii'),max_num_fields=4,errors='strict')
            addr=target(f['address'][0])
            msg=packet(f['code'][0],f['email'][0],f['password'][0])
            with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as sock:
                sock.sendto(msg,addr)
        except (KeyError,UnicodeError):
            return self.show('Please complete all fields.')
        except ValueError as exc:
            return self.show(str(exc))
        except OSError:
            return self.show('Could not reach the network. Check your Wi-Fi and try again.')
        self.server.sent=True
        self.show(sent=True)

def main():
    import time
    with HTTPServer(('127.0.0.1',0),Page) as server:
        server.host='127.0.0.1:'+str(server.server_port)
        server.route='/'+secrets.token_urlsafe(24)
        server.sent=False
        server.timeout=1
        url='http://'+server.host+server.route
        print('Open this local page on this computer only:',url)
        webbrowser.open(url)
        end=time.monotonic()+300
        while not server.sent and time.monotonic()<end:
            server.handle_request()

if __name__=='__main__':
    main()
