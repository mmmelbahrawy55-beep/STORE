#pragma once
#include "repository.h"
#include <map>
namespace stockflow {
using Fields = std::multimap<std::string,std::string>;
struct Reply {
    int status;
    std::string type, body;
};
Fields parseForm(const std::string& input);
Reply api(Repository& repo,const std::string& method,const std::string& path,const Fields& fields);
void serve(Repository& repo,int port,bool openBrowser,bool presentation);
void console(Repository& repo,const std::string& shop);
}
