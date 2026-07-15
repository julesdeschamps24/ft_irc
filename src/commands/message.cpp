#include "Server.hpp"
#include <iostream>

// ===== PARTIE B : messagerie & connexion (PRIVMSG / PING / QUIT) =====

// Envoie le message a la cible.
// params[0] = destinataire (un pseudo OU un channel #xxx), params[1] = le texte.
// Si c'est un channel -> renvoie le message a tous ses membres (sauf l'auteur).
void  Server::handlePrivmsg(Client& client, const std::vector<std::string>& params)
{
    if(client.isRegistered() == false)
    {
        sendReply(client, "451", ":You have not registered");
        return;
    }
    if(params.empty())
    {
        sendReply(client, "411", ":No recipient given (PRIVMSG)");
        return;
    }
    if(params.size() < 2 || params[1].empty())
    {
        sendReply(client, "412", ":No text to send");
        return;
    }

    const std::string&  target = params[0];
    const std::string&  text = params[1];
    std::string  line = ":" + client.getNickname() + "!" + client.getUsername()
        + "@localhost PRIVMSG " + target + " :" + text + "\r\n";

    if(target[0] == '#' || target[0] == '&')
    {
        std::map<std::string, Channel*>::iterator  it = _channels.find(target);
        if(it == _channels.end())
        {
            sendReply(client, "403", target + " :No such channel");
            return;
        }

        Channel*  channel = it->second;
        if(channel->hasMember(&client) == false)
        {
            sendReply(client, "404", target + " :Cannot send to channel");
            return;
        }

        const std::set<Client*>&           members = channel->getMembers();
        std::set<Client*>::const_iterator  mit;

        for(mit = members.begin(); mit != members.end(); ++mit)
        {
            if(*mit != &client)
                sendToClient(**mit, line);
        }
        return;
    }

    Client*  dest = findClientByNickname(target);
    if(dest == NULL)
    {
        sendReply(client, "401", target + " :No such nick/channel");
        return;
    }
    sendToClient(*dest, line);
}

// Le client envoie "PING <token>", le serveur repond "PONG <token>".
void  Server::handlePing(Client& client, const std::vector<std::string>& params)
{
    if(params.empty())
        return;
    sendToClient(client, "PONG :" + params[0] + "\r\n");
}

// Previent les channels du client qu'il part, puis le deconnecte.
void  Server::handleQuit(Client& client, const std::vector<std::string>& params)
{
    std::string  reason = params.empty() ? "Client Quit" : params[0];
    std::string  line = ":" + client.getNickname() + "!" + client.getUsername()
        + "@localhost QUIT :" + reason + "\r\n";

    std::map<std::string, Channel*>::iterator  it;
    for(it = _channels.begin(); it != _channels.end(); ++it)
    {
        Channel*  channel = it->second;
        if(channel->hasMember(&client) == false)
            continue;

        const std::set<Client*>&           members = channel->getMembers();
        std::set<Client*>::const_iterator  mit;

        for(mit = members.begin(); mit != members.end(); ++mit)
        {
            if(*mit != &client)
                sendToClient(**mit, line);
        }
        channel->removeMember(&client);
    }

    std::cout << "[#" << client.getFd() << "] QUIT (" << reason << ")" << std::endl;
    removeClient(client.getFd());
}
