// Cloud storage over WebDAV (Nextcloud, ownCloud, Koofr, a home NAS...). Windows does the encryption and checks certificates.
#pragma once
#include <functional>
#include <string>
#include <vector>
struct CloudAcc { std::string url, user, pass; };
struct CloudItem { std::string name, href, date; double size = 0; };
using CloudProgress = std::function<bool(double)>;
bool cloudLoad(CloudAcc &a);                        // the password is stored encrypted for this Windows user
void cloudSave(const CloudAcc &a);
void cloudForget();
// All return "" or a message for the user. Files live in a "FeatherCut" folder on the server.
std::string cloudList(const CloudAcc &a, std::vector<CloudItem> &out);
std::string cloudUpload(const CloudAcc &a, const std::string &file, const std::string &name, const CloudProgress &p);
std::string cloudDownload(const CloudAcc &a, const CloudItem &i, const std::string &file, const CloudProgress &p);
std::string cloudDelete(const CloudAcc &a, const CloudItem &i);
