// The Creator's jobs, kept by the server: this side keeps a copy of every published one on disk, where Gori Online reads it
// (races in GoriOnline\Races, the rest in GoriOnline\Created, as created-<id>.xml), and publishes / deletes your own.
#pragma once
#include <string>
#include "protocol/protocol.h"

namespace creations {
void Frame();                                                     // asks for the list after a login, fetches what is new, one at a time
void OnList(const proto::CreationListMsg &m);
void OnData(const proto::CreationDataMsg &m);
void OnResult(const proto::CreationResultMsg &m);
bool Publish(const std::string &id, const std::string &kind, const std::string &title, const std::string &data);
bool Delete(const std::string &id);
std::string ListText();                                           // "id|kind|title|author|rev|mine" lines
std::string TakeResult();                                         // "ok|id|reason" of the last answer, once; "" = none
}  // namespace creations
