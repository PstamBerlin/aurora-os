#!/usr/bin/env python3
"""A pretend mail server for mail-test.sh: IMAP and SMTP on this machine, without TLS, with one account and three
mails. It writes its two ports to <dir>/ports and every mail it is sent to <dir>/sent-N.eml.

    mail-server.py <dir>        (address test@example.com, password "abcd efgh" typed, "abcdefgh" sent)
"""
import base64
import os
import socketserver
import sys
import threading

OUT = sys.argv[1]
USER, PASSWORD = "test@example.com", "abcdefgh"

PICTURE = base64.b64decode(
    "iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR42mNkYPhfDwAChwGA60e6kgAAAABJRU5ErkJggg==")
MAILS = {
    101: (b"From: Oma <oma@example.com>\r\nTo: test@example.com\r\nSubject: Frohe Weihnachten\r\n"
          b"Date: Thu, 24 Dec 2026 18:30:00 +0100\r\nMessage-ID: <one@example.com>\r\n"
          b"Content-Type: text/plain; charset=utf-8\r\n\r\nFrohe Weihnachten!\r\n"),
    102: (b"From: =?UTF-8?Q?J=C3=BCrgen?= <j@example.com>\r\nTo: test@example.com\r\nSubject: A picture\r\n"
          b"Date: Fri, 25 Dec 2026 09:05:00 +0100\r\nMessage-ID: <two@example.com>\r\n"
          b"Content-Type: multipart/mixed; boundary=xx\r\n\r\n--xx\r\nContent-Type: text/plain; charset=utf-8\r\n\r\n"
          b"Look at this.\r\n--xx\r\nContent-Type: image/png\r\nContent-Disposition: attachment; filename=\"dot.png\"\r\n"
          b"Content-Transfer-Encoding: base64\r\n\r\n" + base64.encodebytes(PICTURE).replace(b"\n", b"\r\n") +
          b"--xx--\r\n"),
    103: (b"From: shop@example.org\r\nTo: test@example.com\r\nSubject: =?UTF-8?B?QW5nZWJvdCDigqw1?=\r\n"
          b"Date: Fri, 25 Dec 2026 10:00:00 +0100\r\nMessage-ID: <three@example.org>\r\n"
          b"Content-Type: text/html; charset=utf-8\r\n\r\n<html><body><h1>Nur heute</h1><p>Alles f&uuml;r &euro;5</p>"
          b"</body></html>\r\n"),
}
ENVELOPES = [
    (101, "\\Seen", '"Thu, 24 Dec 2026 18:30:00 +0100" "Frohe Weihnachten" (("Oma" NIL "oma" "example.com"))'),
    (102, "", '"Fri, 25 Dec 2026 09:05:00 +0100" "A picture" (("=?UTF-8?Q?J=C3=BCrgen?=" NIL "j" "example.com"))'),
    (103, "", '"Fri, 25 Dec 2026 10:00:00 +0100" "=?UTF-8?B?QW5nZWJvdCDigqw1?=" ((NIL NIL "shop" "example.org"))'),
]
sent = [0]
lock = threading.Lock()


class Imap(socketserver.StreamRequestHandler):
    def say(self, text):
        self.wfile.write(text.encode() + b"\r\n")

    def handle(self):
        self.say("* OK pretend IMAP ready")
        logged = False
        for raw in self.rfile:
            line = raw.decode("utf-8", "replace").rstrip("\r\n")
            tag, _, rest = line.partition(" ")
            command = rest.upper()
            if command.startswith("CAPABILITY"):
                self.say("* CAPABILITY IMAP4rev1")
                self.say(tag + " OK done")
            elif command.startswith("LOGIN"):
                words = [w.strip('"') for w in rest.split(" ")[1:]]
                logged = words == [USER, PASSWORD]
                self.say(tag + (" OK logged in" if logged else " NO [AUTHENTICATIONFAILED] wrong"))
            elif command.startswith("LOGOUT"):
                self.say("* BYE")
                self.say(tag + " OK")
                return
            elif not logged:
                self.say(tag + " BAD log in first")
            elif command.startswith("EXAMINE") or command.startswith("SELECT"):
                self.say("* %d EXISTS" % len(MAILS))
                self.say("* OK [UIDVALIDITY 1]")
                self.say(tag + " OK [READ-WRITE] done")
            elif command.startswith("FETCH"):
                first, _, last = rest.split(" ")[1].partition(":")
                for n in range(int(first), int(last or first) + 1):
                    uid, flags, envelope = ENVELOPES[n - 1]
                    self.say("* %d FETCH (UID %d FLAGS (%s) ENVELOPE (%s NIL NIL NIL NIL NIL NIL NIL))" % (n, uid, flags, envelope))
                self.say(tag + " OK done")
            elif command.startswith("UID FETCH"):
                uid = int(rest.split(" ")[2])
                if uid in MAILS:
                    body = MAILS[uid]
                    self.wfile.write(b"* 1 FETCH (UID %d BODY[] {%d}\r\n" % (uid, len(body)) + body + b")\r\n")
                    self.say(tag + " OK done")
                else:
                    self.say(tag + " NO no such mail")
            else:
                self.say(tag + " BAD " + command)


class Smtp(socketserver.StreamRequestHandler):
    def say(self, text):
        self.wfile.write(text.encode() + b"\r\n")

    def handle(self):
        self.say("220 pretend SMTP ready")
        logged, to = False, []
        for raw in self.rfile:
            line = raw.decode("utf-8", "replace").rstrip("\r\n")
            command = line.upper()
            if command.startswith("EHLO"):
                self.say("250-localhost")
                self.say("250 AUTH PLAIN")
            elif command.startswith("AUTH PLAIN"):
                given = line.split(" ")[2] if len(line.split(" ")) > 2 else ""
                if not given:
                    self.say("334 ")
                    given = self.rfile.readline().decode().strip()
                parts = base64.b64decode(given).split(b"\0")
                logged = parts[-2:] == [USER.encode(), PASSWORD.encode()]
                self.say("235 ok" if logged else "535 wrong")
            elif command.startswith("MAIL FROM"):
                self.say("250 ok" if logged else "530 log in first")
            elif command.startswith("RCPT TO"):
                to.append(line.split(":", 1)[1].strip())
                self.say("250 ok")
            elif command == "DATA":
                self.say("354 go on")
                data = b""
                for more in self.rfile:
                    if more == b".\r\n":
                        break
                    data += more[1:] if more.startswith(b"..") else more
                with lock:
                    sent[0] += 1
                    with open(os.path.join(OUT, "sent-%d.eml" % sent[0]), "wb") as f:
                        f.write(("X-Rcpt: " + ",".join(to) + "\r\n").encode() + data)
                self.say("250 taken")
            elif command == "QUIT":
                self.say("221 bye")
                return
            else:
                self.say("500 " + command)


class Server(socketserver.ThreadingTCPServer):
    allow_reuse_address = True
    daemon_threads = True


imap, smtp = Server(("127.0.0.1", 0), Imap), Server(("127.0.0.1", 0), Smtp)
threading.Thread(target=imap.serve_forever, daemon=True).start()
with open(os.path.join(OUT, "ports"), "w") as f:
    f.write("%d %d\n" % (imap.server_address[1], smtp.server_address[1]))
smtp.serve_forever()
