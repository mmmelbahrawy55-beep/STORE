#include "interface.h"
#include <algorithm>
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <shellapi.h>
using Socket=SOCKET;
const Socket bad=INVALID_SOCKET;
static void closeSocket(Socket s){closesocket(s);}
#else
#include <arpa/inet.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket=int;
const Socket bad=-1;
static void closeSocket(Socket s){close(s);}
#endif

namespace stockflow {
static Reply plain(int code,const char* msg){return {code,"text/plain; charset=utf-8",msg};}
static std::string lower(std::string v) {
    for(char& c:v) c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return v;
}
static Reply request(Socket fd,Repository& repo) {
    std::string bytes;char block[4096];
    auto receive=[&]() {
        int n=static_cast<int>(recv(fd,block,sizeof(block),0));
        if(n<=0) return false;
        bytes.append(block,static_cast<std::size_t>(n));return true;
    };
    std::size_t end;
    while ((end=bytes.find("\r\n\r\n"))==std::string::npos) {
        if(bytes.size()>16384 || !receive()) return plain(400,"Incomplete request");
    }
    if(end>16384) return plain(400,"Header too large");
    std::istringstream head(bytes.substr(0,end));
    std::string method,target,version,line;
    if(!std::getline(head,line)) return plain(400,"Missing request");
    std::istringstream first(line); first>>method>>target>>version;
    std::map<std::string,std::string> headers;
    while(std::getline(head,line)) {
        auto sep=line.find(':');if(sep==std::string::npos) return plain(400,"Invalid header");
        auto key=lower(trimmed(line.substr(0,sep)));
        headers[key]=trimmed(line.substr(sep+1));
    }
    const std::string host=lower(headers["host"]);
    const std::string hostname=host.substr(0,host.find(':'));
    if(hostname!="127.0.0.1" && hostname!="localhost") return plain(403,"Local address required");
    auto q=target.find('?');auto path=target.substr(0,q);
    if(path.compare(0,5,"/api/")==0) {
        Fields fields;
        if(method=="POST"){
            if(headers["x-stockflow"]!="1" || headers["sec-fetch-site"]=="cross-site") return plain(403,"Forbidden");
            if(headers["content-type"].find("application/x-www-form-urlencoded")!=0) return plain(415,"Form data required");
            std::size_t length=static_cast<std::size_t>(decimalInteger(headers["content-length"],32768));
            while(bytes.size()-end-4<length) if(!receive()) return plain(400,"Incomplete body");
            fields=parseForm(bytes.substr(end+4,length));
        } else if(method=="GET") fields=parseForm(q==std::string::npos?"":target.substr(q+1));
        else return plain(405,"Method not allowed");
        return api(repo,method,path,fields);
    }
    if(method!="GET" && method!="HEAD") return plain(405,"Method not allowed");
    static const std::map<std::string,std::string> assets={
        {"/index.html","text/html; charset=utf-8"},{"/css/style.css","text/css; charset=utf-8"},
        {"/js/transport.js","application/javascript; charset=utf-8"},
        {"/js/common.js","application/javascript; charset=utf-8"},
        {"/js/views.js","application/javascript; charset=utf-8"},
        {"/js/forms.js","application/javascript; charset=utf-8"},
        {"/js/app.js","application/javascript; charset=utf-8"},{"/assets/arabic.woff2","font/woff2"},
        {"/assets/products.webp","image/webp"},{"/assets/brand.png","image/png"},
        {"/assets/icons.png","image/png"},{"/assets/innovation-university.png","image/png"}
    };
    if(path=="/") path="/index.html";
    auto entry=assets.find(path);
    if(entry==assets.end()) return plain(404,"Not found");
    std::ifstream file(("web"+path).c_str(),std::ios::binary);
    if(!file) return plain(404,"App file missing");
    std::ostringstream content;content<<file.rdbuf();
    return {200,entry->second,method=="HEAD"?"":content.str()};
}
static void respond(Socket fd,Repository& repo) {
    Reply reply;
    try {reply=request(fd,repo);}
    catch(const RuleError&){reply=plain(400,"Invalid request");}
    catch(const std::exception&){reply=plain(500,"Request failed");}
    std::ostringstream head;
    head<<"HTTP/1.1 "<<reply.status<<" "<<(reply.status==200?"OK":"Error")
        <<"\r\nConnection: close\r\nContent-Type: "<<reply.type
        <<"\r\nX-Content-Type-Options: nosniff\r\nCache-Control: no-store\r\n"
        <<"Content-Security-Policy: default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self'; font-src 'self'; connect-src 'self'; base-uri 'none'; form-action 'self'\r\n"
        <<"Content-Length: "<<reply.body.size()<<"\r\n\r\n";
    auto bytes=head.str()+reply.body;
    std::size_t sent=0;
    while(sent<bytes.size()) {
        int n=static_cast<int>(send(fd,bytes.data()+sent,static_cast<int>(std::min<std::size_t>(bytes.size()-sent,32768)),0));
        if(n<=0) break;
        sent+=static_cast<std::size_t>(n);
    }
}
static void showBrowser(const std::string& url) {
#ifdef _WIN32
    ShellExecuteA(nullptr,"open",url.c_str(),nullptr,nullptr,SW_SHOWNORMAL);
#elif defined(__APPLE__)
    std::system(("open '"+url+"' >/dev/null 2>&1 &").c_str());
#else
    std::system(("xdg-open '"+url+"' >/dev/null 2>&1 &").c_str());
#endif
}
void serve(Repository& repo,int port,bool openBrowser,bool presentation) {
#ifdef _WIN32
    WSADATA w;if(WSAStartup(MAKEWORD(2,2),&w)!=0) throw std::runtime_error("Network initialization failed");
#else
    std::signal(SIGPIPE,SIG_IGN);
#endif
    Socket server=socket(AF_INET,SOCK_STREAM,0);
    if(server==bad) throw std::runtime_error("Cannot open a local socket");
    int reuse=1;
#ifdef _WIN32
    setsockopt(server,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&reuse),sizeof(reuse));
#else
    setsockopt(server,SOL_SOCKET,SO_REUSEADDR,&reuse,sizeof(reuse));
#endif
    sockaddr_in addr{};addr.sin_family=AF_INET;addr.sin_port=htons(static_cast<unsigned short>(port));
    addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    if(bind(server,reinterpret_cast<sockaddr*>(&addr),sizeof(addr))!=0 || listen(server,16)!=0) {
        closeSocket(server);throw std::runtime_error("Cannot use this port. Close the other copy or choose --port NUMBER.");
    }
    if (port == 0) {
#ifdef _WIN32
        int length = sizeof(addr);
#else
        socklen_t length = sizeof(addr);
#endif
        if (getsockname(server, reinterpret_cast<sockaddr*>(&addr), &length) != 0) {
            closeSocket(server);
            throw std::runtime_error("Cannot read the local port.");
        }
        port = ntohs(addr.sin_port);
    }
    const std::string url = "http://127.0.0.1:" + std::to_string(port) + (presentation ? "/?shop=demo#products" : "/");
    std::cout << "StockFlow  " << url << "  |  Ctrl+C to exit" << std::endl;
    if (openBrowser) showBrowser(url);
    std::vector<Socket> clients;
    for (;;) {
        fd_set ready;FD_ZERO(&ready);FD_SET(server,&ready);
        Socket maxSocket=server;
        for(Socket c:clients){FD_SET(c,&ready);if(c>maxSocket) maxSocket=c;}
        if(select(static_cast<int>(maxSocket+1),&ready,nullptr,nullptr,nullptr)<=0) continue;
        for(auto it=clients.begin();it!=clients.end();) {
            if(!FD_ISSET(*it,&ready)){++it;continue;}
            respond(*it,repo);closeSocket(*it);it=clients.erase(it);
        }
        if(FD_ISSET(server,&ready)) {
            Socket fd=accept(server,nullptr,nullptr);
            if(fd==bad) continue;
#ifndef _WIN32
            if(fd>=FD_SETSIZE){closeSocket(fd);continue;}
#endif
            if(clients.size()>=24){closeSocket(fd);continue;}
#ifdef _WIN32
            DWORD t=3000;
#else
            timeval t{3,0};
#endif
            setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,reinterpret_cast<const char*>(&t),sizeof(t));
            setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,reinterpret_cast<const char*>(&t),sizeof(t));
            clients.push_back(fd);
        }
    }
}
}
