// The two small things src/fetch/secret.cpp (the sealed password) wants from the rest of banana-fetch, which
// aurora-mail doesn't link: its file servers' code brings libssh2 and libsmb2 with it.
#include "mime.h"
#include "../fetch/remote.h"
#include <cctype>

namespace banana { namespace fetch {

std::string lower(std::string s)
{
	for (auto& c : s) c = (char)tolower((unsigned char)c);
	return s;
}

std::string base64(const unsigned char* p, size_t n, bool pad)
{
	std::string out = mail::base64(std::string((const char*)p, n));
	if (!pad) while (!out.empty() && out.back() == '=') out.pop_back();
	return out;
}

} }
