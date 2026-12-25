// Aurora OS's Mail: a mail as it comes from the server (RFC 5322 with MIME parts) read into what is shown, and a
// mail to send written the same way. No network here: aurora-mail (main.cpp) fetches and sends, tests feed it text.
#pragma once
#include <string>
#include <vector>

namespace mail {

struct Attachment
{
	int index = 0;			// which part of the mail, counted as they come
	std::string type, name;		// "image/jpeg", "holiday.jpg"
	std::string data;		// as it is, decoded
};

struct Message
{
	std::string from, to, subject, date, replyTo, id;	// headers, readable (UTF-8)
	std::string text;		// the body as plain text: the text part, else the HTML part without its tags
	std::vector<Attachment> files;	// everything that isn't the body
};

// "=?utf-8?B?...?=" and "=?iso-8859-1?Q?...?=" in a header, as UTF-8
std::string decodeWords(const std::string& header);
// bytes in a named character set, as UTF-8 (UTF-8, ASCII, Latin-1, Latin-9 and Windows-1252; anything else is kept
// where it is ASCII and "?" where it isn't)
std::string toUtf8(const std::string& bytes, const std::string& charset);
std::string htmlToText(const std::string& html);
std::string base64(const std::string& bytes);
bool unbase64(const std::string& text, std::string& bytes);

Message parse(const std::string& raw);

// just the address of "Name <a@b.c>" (or of "a@b.c"); "" when there is none
std::string address(const std::string& header);

struct Draft { std::string from, to, subject, text, inReplyTo; };
// the mail as it is sent; id: its Message-ID's first half, date: an RFC 5322 date
std::string compose(const Draft& d, const std::string& date, const std::string& id);

// one "* 12 FETCH (UID 34 FLAGS (\Seen) ENVELOPE (...))" line of an IMAP answer
struct Row { long uid = 0; bool seen = false; std::string date, from, subject; };
bool parseRow(const std::string& line, Row& row);

}
