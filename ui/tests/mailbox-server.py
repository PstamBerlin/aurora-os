#!/usr/bin/env python3
"""A mailbox for the tests (what src/near/mailbox.sql makes of a database), on this computer only.
mailbox-server.py FOLDER: writes its port into FOLDER/port and what lies in it into FOLDER/letters; while there is a
file FOLDER/broken it answers nothing but errors."""
import http.server
import json
import os
import re
import sys

folder = sys.argv[1]
letters, count = [], 0


class Mailbox(http.server.BaseHTTPRequestHandler):
    def log_message(self, *a):
        pass

    def do_POST(self):
        global letters, count
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        name, code, out = self.path.rsplit("/", 1)[1], 200, "ok"
        if os.path.exists(folder + "/broken"):
            code, out = 503, "broken"
        elif self.headers["apikey"] != "sb_publishable_test" or not self.path.startswith("/rest/v1/rpc/"):
            code, out = 401, "who?"
        elif name == "letter_put":
            if not re.fullmatch("[0-9a-f]{32}", body["to_box"]) or len(body["what"]) > 90000:
                out = "no"
            elif sum(b == body["to_box"] for _, b, _ in letters) >= 200:
                out = "full"
            else:
                count += 1
                letters.append((count, body["to_box"], body["what"]))
        elif name == "letters_take":
            boxes = body["boxes"].split(",")
            out = ";".join("%d %s %s" % l for l in letters if l[1] in boxes) if letters else ""
        elif name == "letters_done":
            gone = body["which"].split(";")
            letters = [l for l in letters if "%d %s" % l[:2] not in gone]
        with open(folder + "/letters.new", "w") as f:
            f.writelines("%d %s %s\n" % l for l in letters)
        os.rename(folder + "/letters.new", folder + "/letters")
        out = json.dumps(out).encode()
        self.send_response(code)
        self.send_header("Content-Length", str(len(out)))
        self.end_headers()
        self.wfile.write(out)


server = http.server.HTTPServer(("127.0.0.1", 0), Mailbox)
with open(folder + "/port.new", "w") as f:
    f.write(str(server.server_port))
os.rename(folder + "/port.new", folder + "/port")
server.serve_forever()
