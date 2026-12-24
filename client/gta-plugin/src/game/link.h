// Friends' servers over the internet: LocalOnline\LocalOnlineLink.dll (link/, Rust) turns an invite code into a UDP port
// on this PC that is the host's game server, and a TCP port that is the host's GodEye. No ports to open anywhere.
#pragma once
#include <string>

namespace link {

struct Status { int phase = 0, rtt = 0, webPort = 0; bool direct = false; std::string text; };   // phase: 0 off, 1 connecting, 2 up, 3 refused

void Init(const std::string &dir);                    // <GTA folder>\LocalOnline\ (invite.txt, link.key and the DLL live there)
bool Installed();                                     // the DLL is there and loads
bool HasInvite();
bool Use();                                           // the invite is the server in use (not the address of client.toml)
void SetUse(bool on);                                 // kept in invite.txt
bool TakeInvite(const std::string &text, std::string &error);   // any text with a code in it; kept and put in use
bool PasteInvite(std::string &error);                 // from the clipboard
std::string ServerId();                               // short name of the invite's host: each server has its own cache
int Start(const std::string &playerName);             // the local UDP port, 0 = failed (Get().text says why); again = the same one
void Stop();
Status Get();
std::string Line();                                   // "Invite: connected, 34 ms, direct"

}  // namespace link
