#include "Server.hpp"
#include "error.hpp"
#include "Message.hpp"
#include <iostream>
#include <cstring>
#include <cctype>
#include <csignal>
#include <cerrno>
#include <set>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <netinet/in.h>

extern volatile sig_atomic_t g_stop;

Server::Server()
    : _port(0), _password(""), _listenFd(-1)
{}

Server::Server(int port, const std::string& password)
    : _port(port), _password(password), _listenFd(-1)
{
    initHandlers();
}

Server::Server(const Server& copy)
{
    *this = copy;
}

Server& Server::operator=(const Server& other)
{
    if(this != &other)
    {
        _port = other._port;
        _password = other._password;
        _listenFd = other._listenFd;
        _pollFds = other._pollFds;
        _clients = other._clients;
        _channels = other._channels;
        _handlers = other._handlers;
    }
    return(*this);
}

Server::~Server()
{
    std::map<int, Client*>::iterator           it;
    std::map<std::string, Channel*>::iterator  cit;

    for(it = _clients.begin(); it != _clients.end(); ++it)
    {
        close(it->first);
        delete it->second;
    }
    for(cit = _channels.begin(); cit != _channels.end(); ++cit)
        delete cit->second;
    if(_listenFd != -1)
        close(_listenFd);
}

void  Server::setup()
{
    _listenFd = socket(AF_INET, SOCK_STREAM, 0);
    if(_listenFd < 0)
        throwSystemError("socket");

    int opt = 1;
    if(setsockopt(_listenFd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0)
        throwSystemError("setsockopt");

    if(fcntl(_listenFd, F_SETFL, O_NONBLOCK) < 0)
        throwSystemError("fcntl");

    struct sockaddr_in  addr;
    std::memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(_port);

    if(bind(_listenFd, (struct sockaddr*)&addr, sizeof(addr)) < 0)
        throwSystemError("bind");

    if(listen(_listenFd, SOMAXCONN) < 0)
        throwSystemError("listen");

    std::cout << "ircserv listening on port " << _port << std::endl;
}

void  Server::acceptClient()
{
    int  clientFd = accept(_listenFd, NULL, NULL);
    if(clientFd < 0)
        return;
    if(fcntl(clientFd, F_SETFL, O_NONBLOCK) < 0)
    {
        close(clientFd);
        return;
    }

    _clients[clientFd] = new Client(clientFd);

    struct pollfd  pfd;
    pfd.fd = clientFd;
    pfd.events = POLLIN;
    pfd.revents = 0;
    _pollFds.push_back(pfd);
}

bool  Server::receiveFromClient(int fd)
{
    char     buf[4096];
    ssize_t  r = recv(fd, buf, sizeof(buf), 0);

    if(r <= 0)
        return(false);

    Client*  client = _clients[fd];
    client->appendToReadBuffer(std::string(buf, r));

    std::string  line;
    while(client->shouldDisconnect() == false && client->extractLine(line))
        dispatch(*client, parseMessage(line));
    return(client->shouldDisconnect() == false);
}

void  Server::sendToClient(Client& client, const std::string& message)
{
    client.appendToWriteBuffer(message);
}

void  Server::sendReply(Client& client, const std::string& code, const std::string& message)
{
    std::string  target = client.getNickname().empty() ? "*" : client.getNickname();
    sendToClient(client, ":" + std::string(SERVERNAME) + " " + code + " " + target + " " + message + "\r\n");
}

Client*  Server::findClientByNickname(const std::string& nickname) const
{
    std::map<int, Client*>::const_iterator  it;

    for(it = _clients.begin(); it != _clients.end(); ++it)
    {
        if(it->second->getNickname() == nickname)
            return(it->second);
    }
    return(NULL);
}

void  Server::broadcastToChannel(Channel& channel, const std::string& message, Client* except)
{
    const std::set<Client*>&           members = channel.getMembers();
    std::set<Client*>::const_iterator  it;

    for(it = members.begin(); it != members.end(); ++it)
        if(*it != except)
            sendToClient(**it, message);
}

void  Server::removeClientFromChannels(Client* client, const std::string& quitReason)
{
    std::string        quitMsg = ":" + client->getPrefix() + " QUIT :" + quitReason + "\r\n";
    std::set<Client*>  notified;

    std::map<std::string, Channel*>::iterator  it = _channels.begin();
    while(it != _channels.end())
    {
        Channel*  channel = it->second;

        if(channel->hasMember(client))
        {
            const std::set<Client*>&           members = channel->getMembers();
            std::set<Client*>::const_iterator  m;
            for(m = members.begin(); m != members.end(); ++m)
                if(*m != client && notified.insert(*m).second)
                    sendToClient(**m, quitMsg);
            channel->removeMember(client);
        }
        if(channel->isEmpty())
        {
            std::map<std::string, Channel*>::iterator  dead = it++;
            delete dead->second;
            _channels.erase(dead);
        }
        else
            ++it;
    }
}

bool  Server::flushClient(int fd)
{
    Client*  client = _clients[fd];

    if(client->hasDataToWrite() == false)
        return(true);

    const std::string&  buf = client->getWriteBuffer();
    ssize_t             sent = send(fd, buf.c_str(), buf.size(), 0);
    if(sent <= 0)
        return(false);
    client->consumeWriteBuffer(static_cast<std::string::size_type>(sent));
    return(true);
}

void  Server::removeClient(int fd)
{
    std::map<int, Client*>::iterator  it = _clients.find(fd);
    if(it == _clients.end())
        return;

    Client*      client = it->second;
    std::string  reason = client->shouldDisconnect() ? client->getQuitReason() : "Connection closed";

    removeClientFromChannels(client, reason);
    if(client->hasDataToWrite())
        send(fd, client->getWriteBuffer().c_str(), client->getWriteBuffer().size(), 0);
    close(fd);
    delete client;
    _clients.erase(it);

    for(size_t i = 0; i < _pollFds.size(); i++)
    {
        if(_pollFds[i].fd == fd)
        {
            _pollFds.erase(_pollFds.begin() + i);
            break;
        }
    }
}

void  Server::initHandlers()
{
    _handlers["PASS"] = &Server::handlePass;
    _handlers["NICK"] = &Server::handleNick;
    _handlers["USER"] = &Server::handleUser;
    _handlers["CAP"] = &Server::handleCap;
    _handlers["PRIVMSG"] = &Server::handlePrivmsg;
    _handlers["PING"] = &Server::handlePing;
    _handlers["QUIT"] = &Server::handleQuit;
    _handlers["JOIN"] = &Server::handleJoin;
    _handlers["PART"] = &Server::handlePart;
    _handlers["KICK"] = &Server::handleKick;
    _handlers["INVITE"] = &Server::handleInvite;
    _handlers["TOPIC"] = &Server::handleTopic;
    _handlers["MODE"] = &Server::handleMode;
}

void  Server::handleCap(Client& client, const std::vector<std::string>& params)
{
    if(params.empty())
        return;
    if(params[0] == "LS" || params[0] == "LIST")
        sendToClient(client, std::string(":") + SERVERNAME + " CAP * " + params[0] + " :\r\n");
    else if(params[0] == "REQ")
        sendToClient(client, std::string(":") + SERVERNAME + " CAP * NAK :"
            + (params.size() > 1 ? params[1] : "") + "\r\n");
}

void  Server::dispatch(Client& client, const Message& msg)
{
    if(msg.command.empty())
        return;

    std::string  cmd = msg.command;
    for(size_t i = 0; i < cmd.size(); i++)
        cmd[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(cmd[i])));

    std::map<std::string, HandlerType>::iterator  it = _handlers.find(cmd);
    if(it == _handlers.end())
    {
        if(client.isRegistered())
            sendReply(client, "421", msg.command + " :Unknown command");
        return;
    }
    if(client.isRegistered() == false
        && cmd != "PASS" && cmd != "NICK" && cmd != "USER"
        && cmd != "CAP" && cmd != "QUIT" && cmd != "PING")
    {
        sendReply(client, "451", ":You have not registered");
        return;
    }
    (this->*(it->second))(client, msg.params);
}

void  Server::run()
{
    struct pollfd  listenPfd;

    listenPfd.fd = _listenFd;
    listenPfd.events = POLLIN;
    listenPfd.revents = 0;
    _pollFds.push_back(listenPfd);

    while(g_stop == 0)
    {
        for(size_t i = 0; i < _pollFds.size(); i++)
        {
            _pollFds[i].events = POLLIN;
            if(_pollFds[i].fd == _listenFd)
                continue;
            std::map<int, Client*>::iterator  c = _clients.find(_pollFds[i].fd);
            if(c != _clients.end() && c->second->hasDataToWrite())
                _pollFds[i].events = POLLIN | POLLOUT;
        }

        if(poll(&_pollFds[0], _pollFds.size(), -1) < 0)
        {
            if(errno == EINTR)
                continue;
            throwSystemError("poll");
        }

        std::vector<int>  toRemove;
        size_t            n = _pollFds.size();

        for(size_t i = 0; i < n; i++)
        {
            short  re = _pollFds[i].revents;
            int    fd = _pollFds[i].fd;

            if(re == 0)
                continue;
            if(fd == _listenFd)
            {
                if(re & POLLIN)
                    acceptClient();
                continue;
            }
            if((re & (POLLHUP | POLLERR | POLLNVAL))
                || ((re & POLLIN) && receiveFromClient(fd) == false))
            {
                toRemove.push_back(fd);
                continue;
            }
            if((re & POLLOUT) && flushClient(fd) == false)
                toRemove.push_back(fd);
        }
        for(size_t i = 0; i < toRemove.size(); i++)
            removeClient(toRemove[i]);
    }
}
