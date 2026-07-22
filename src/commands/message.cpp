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

// Comme PRIVMSG mais NOTICE ne doit jamais generer de reponse automatique
// (ni erreur, ni accuse). On relaie si la cible existe, sinon on ignore.
void  Server::handleNotice(Client& client, const std::vector<std::string>& params)
{
    if(params.size() < 2 || params[0].empty() || params[1].empty())
        return;

    const std::string&  target = params[0];
    std::string         line = ":" + client.getPrefix() + " NOTICE " + target + " :" + params[1] + "\r\n";

    if(target[0] == '#' || target[0] == '&')
    {
        std::map<std::string, Channel*>::iterator  it = _channels.find(target);
        if(it == _channels.end() || it->second->hasMember(&client) == false)
            return;
        broadcastToChannel(*it->second, line, &client);
        return;
    }

    Client*  dest = findClientByNickname(target);
    if(dest != NULL)
        sendToClient(*dest, line);
}

// Le client envoie "PING <token>", le serveur repond "PONG <token>".
void  Server::handlePing(Client& client, const std::vector<std::string>& params)
{
    if(params.empty())
        return;
    sendToClient(client, "PONG :" + params[0] + "\r\n");
}

// Marque le client pour deconnexion. Le broadcast du QUIT vers les channels
// et le nettoyage sont faits par le moteur (removeClient), apres la boucle
// dispatch, pour ne pas invalider les structures pendant l'iteration.
void  Server::handleQuit(Client& client, const std::vector<std::string>& params)
{
    std::string  reason = params.empty() ? "Client Quit" : params[0];

    sendToClient(client, "ERROR :Closing link: " + reason + "\r\n");
    client.markForDisconnect("Quit: " + reason);
}
