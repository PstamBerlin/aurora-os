// Aurora OS's Mail: mails as servers send them, read (src/mail/mime.cpp), and a mail to send, written.
//   mail-test
#include "../src/mail/mime.h"
#include <cstdio>
#include <string>

static int failed = 0;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); failed++; } } while (0)

int main()
{
	using namespace mail;
	// headers: encoded words, in both encodings and two character sets, a blank between two of them left out
	CHECK(decodeWords("=?UTF-8?B?R3LDvMOfZQ==?= aus Berlin") == "Gr\xc3\xbc\xc3\x9f" "e aus Berlin");
	CHECK(decodeWords("=?iso-8859-1?Q?M=FCller_&_S=F6hne?=") == "M\xc3\xbcller & S\xc3\xb6hne");
	CHECK(decodeWords("=?utf-8?Q?a?= =?utf-8?Q?b?= c") == "ab c");
	CHECK(decodeWords("plain =? not a word") == "plain =? not a word");
	CHECK(toUtf8("\x80 5", "windows-1252") == "\xe2\x82\xac 5");
	CHECK(toUtf8("ok \xff", "utf-8") == "ok ?");
	CHECK(toUtf8("\xe4", "koi8-r") == "?");
	std::string bytes;
	CHECK(base64("Hello, Mail!") == "SGVsbG8sIE1haWwh" && unbase64("SGVsbG8s\r\nIE1haWwh", bytes) && bytes == "Hello, Mail!");
	CHECK(base64("ab") == "YWI=" && unbase64("YWI=", bytes) && bytes == "ab");
	CHECK(address("Hans Stam <hans@example.com>") == "hans@example.com" && address("a@b.de") == "a@b.de");
	CHECK(address("no address").empty() && address("evil@x.de\r\nBcc: y@z.de").empty());

	// a plain mail, its text quoted-printable in Latin-1
	Message m = parse("From: =?UTF-8?Q?J=C3=BCrgen?= <j@example.com>\r\nTo: hans@example.com\r\nSubject: Hallo\r\n"
		"Date: Fri, 25 Dec 2026 10:00:00 +0100\r\nMessage-ID: <abc@example.com>\r\n"
		"Content-Type: text/plain; charset=\"iso-8859-1\"\r\nContent-Transfer-Encoding: quoted-printable\r\n\r\n"
		"Sch=F6ne Gr=FC=DFe,=\r\n J=FCrgen\r\n");
	CHECK(m.from == "J\xc3\xbcrgen <j@example.com>" && m.subject == "Hallo" && m.id == "<abc@example.com>");
	CHECK(m.text == "Sch\xc3\xb6ne Gr\xc3\xbc\xc3\x9f" "e, J\xc3\xbcrgen" && m.files.empty());

	// text and HTML side by side, and a picture: the text part is the body, the picture a file
	m = parse("From: a@b.c\r\nSubject: With a picture\r\nContent-Type: multipart/mixed; boundary=\"outer\"\r\n\r\n"
		"--outer\r\nContent-Type: multipart/alternative; boundary=inner\r\n\r\n"
		"--inner\r\nContent-Type: text/plain; charset=utf-8\r\n\r\nThe text part.\r\n"
		"--inner\r\nContent-Type: text/html; charset=utf-8\r\n\r\n<p>The <b>HTML</b> part.</p>\r\n--inner--\r\n"
		"--outer\r\nContent-Type: image/png; name=\"dot.png\"\r\nContent-Disposition: attachment; filename=\"dot.png\"\r\n"
		"Content-Transfer-Encoding: base64\r\n\r\niVBORw0K\r\nGgo=\r\n--outer--\r\n");
	CHECK(m.text == "The text part." && m.files.size() == 1);
	CHECK(m.files.size() == 1 && m.files[0].type == "image/png" && m.files[0].name == "dot.png" && m.files[0].data == "\x89PNG\r\n\x1a\n");

	// only HTML: its tags gone, its script and style never shown, entities read
	m = parse("Subject: News\r\nContent-Type: text/html; charset=utf-8\r\n\r\n"
		"<html><head><title>x</title><style>p { color: red }</style></head><body><script>alert(1)</script>"
		"<h1>Hello &amp; welcome</h1><p>Caf&eacute; &#8364;5<br>Second&nbsp;line</p><!-- hidden --></body></html>");
	CHECK(m.text == "Hello & welcome\n\nCaf\xc3\xa9 \xe2\x82\xac" "5\nSecond line");
	CHECK(htmlToText("a<br>b &unknown; c") == "a\nb &unknown; c");
	// a mail cut short, and one that is nothing: no crash, what is there
	m = parse("Subject: Cut\r\nContent-Type: multipart/mixed; boundary=b\r\n\r\n--b\r\nContent-Type: text/plain\r\n\r\nhalf");
	CHECK(m.subject == "Cut");
	CHECK(parse("").text.empty() && parse("\r\n\r\n").subject.empty());

	// a mail to send: an address alone in From and To, the subject encoded when it must be, the text base64, a reply
	// named, and nothing typed can add a header
	Draft d;
	d.from = "hans@example.com"; d.to = "Peter <peter@example.com>"; d.subject = "Gr\xc3\xbc\xc3\x9f" "e\r\nBcc: x@y.z";
	d.text = "Line one\nLine two"; d.inReplyTo = "<abc@example.com>";
	const std::string out = compose(d, "Fri, 25 Dec 2026 10:00:00 +0100", "id1");
	CHECK(out.find("From: <hans@example.com>\r\nTo: <peter@example.com>\r\n") == 0);
	CHECK(out.find("\r\nBcc:") == std::string::npos && out.find("Subject: =?UTF-8?B?") != std::string::npos);
	CHECK(out.find("Message-ID: <id1@example.com>\r\n") != std::string::npos && out.find("In-Reply-To: <abc@example.com>\r\n") != std::string::npos);
	const Message back = parse(out);
	CHECK(back.text == "Line one\nLine two" && back.subject == "Gr\xc3\xbc\xc3\x9f" "e  Bcc: x@y.z");

	// a row of the inbox, as IMAP gives it
	Row r;
	CHECK(parseRow("* 12 FETCH (UID 345 FLAGS (\\Seen \\Answered) ENVELOPE (\"Fri, 25 Dec 2026 10:00:00 +0100\" \"=?UTF-8?Q?Sch=C3=B6n?=\" "
		"((\"Hans \\\"H\\\" Stam\" NIL \"hans\" \"example.com\")) NIL NIL NIL NIL NIL NIL \"<id@x>\"))", r));
	CHECK(r.uid == 345 && r.seen && r.subject == "Sch\xc3\xb6n" && r.from == "Hans \"H\" Stam" && r.date.find("25 Dec") != std::string::npos);
	CHECK(parseRow("* 13 FETCH (ENVELOPE (NIL NIL ((NIL NIL \"shop\" \"example.org\")) NIL NIL NIL NIL NIL NIL NIL) FLAGS () UID 346)", r));
	CHECK(r.uid == 346 && !r.seen && r.from == "shop@example.org" && r.subject.empty());
	CHECK(!parseRow("* 13 EXISTS", r) && !parseRow("* 1 FETCH (UID 2 ENVELOPE (\"unfinished", r));

	if (failed) { printf("mail-test: %d failed\n", failed); return 1; }
	printf("mail-test: all checks passed\n");
	return 0;
}
