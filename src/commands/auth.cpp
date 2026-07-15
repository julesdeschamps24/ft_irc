#include "Server.hpp"
#include <iostream>
#include <cctype>

// ===== PARTIE B : enregistrement (PASS / NICK / USER) =====
// L'ordre d'enregistrement est : PASS -> NICK -> USER.
// Quand les 3 sont OK, marquer le client comme enregistre (setRegistered(true))
// et lui envoyer le message de bienvenue 001.

static bool  isValidNickname(const std::string& nick)
{
    if(nick.empty() || nick.size() > 9)
        return(false);
    if(std::isalpha(static_cast<unsigned char>(nick[0])) == 0 && nick[0] != '_')
        return(false);
    for(size_t i = 1; i < nick.size(); i++)
    {
        char  c = nick[i];
        if(std::isalnum(static_cast<unsigned char>(c)) == 0 && c != '_' && c != '-')
            return(false);
    }
    return(true);
}

// Compare params[0] au mot de passe du serveur.
// Si correct -> client.setPassOk(true). Sinon -> erreur 464.
void  Server::handlePass(Client& client, const std::vector<std::string>& params)
{
    if(client.isRegistered())
    {
        sendReply(client, "462", ":You may not reregister");
        return;
    }
    if(params.empty())
    {
        sendReply(client, "461", "PASS :Not enough parameters");
        return;
    }
    if(params[0] != _password)
    {
        sendReply(client, "464", ":Password incorrect");
        return;
    }
    client.setPassOk(true);
}

// Definit le pseudo (params[0]) via client.setNickname(...).
// Verifie qu'il est valide et pas deja pris -> sinon erreur 432/433.
void  Server::handleNick(Client& client, const std::vector<std::string>& params)
{
    if(params.empty())
    {
        sendReply(client, "431", ":No nickname given");
        return;
    }

    const std::string&  nick = params[0];

    if(isValidNickname(nick) == false)
    {
        sendReply(client, "432", nick + " :Erroneous nickname");
        return;
    }
    if(findClientByNickname(nick) != NULL)
    {
        sendReply(client, "433", nick + " :Nickname is already in use");
        return;
    }

    bool  wasRegistered = client.isRegistered();
    std::string  oldNick = client.getNickname();

    client.setNickname(nick);

    if(wasRegistered)
    {
        sendToClient(client, ":" + oldNick + "!" + client.getUsername() + "@localhost NICK :" + nick + "\r\n");
    }
    else if(client.isPassOk() && client.getUsername().empty() == false)
    {
        client.setRegistered(true);
        sendReply(client, "001", ":Welcome to the Internet Relay Network " + client.getNickname()
            + "!" + client.getUsername() + "@localhost");
    }
}

// Definit username/realname (setUsername / setRealname).
// Si PASS + NICK + USER sont OK -> setRegistered(true) et envoi du 001.
void  Server::handleUser(Client& client, const std::vector<std::string>& params)
{
    if(client.isRegistered())
    {
        sendReply(client, "462", ":You may not reregister");
        return;
    }
    if(params.size() < 4)
    {
        sendReply(client, "461", "USER :Not enough parameters");
        return;
    }

    client.setUsername(params[0]);
    client.setRealname(params[3]);

    if(client.isPassOk() && client.getNickname().empty() == false)
    {
        client.setRegistered(true);
        sendReply(client, "001", ":Welcome to the Internet Relay Network " + client.getNickname()
            + "!" + client.getUsername() + "@localhost");
    }
}
