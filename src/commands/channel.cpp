#include "Server.hpp"
#include <sstream>

static std::vector<std::string>  split(const std::string& s, char sep)
{
    std::vector<std::string>  out;
    std::string               item;
    std::istringstream        iss(s);

    while(std::getline(iss, item, sep))
        out.push_back(item);
    return(out);
}

void  Server::sendNames(Client& client, Channel& channel)
{
    const std::set<Client*>&           members = channel.getMembers();
    std::set<Client*>::const_iterator  it;
    std::string                        names;

    for(it = members.begin(); it != members.end(); ++it)
    {
        if(names.empty() == false)
            names += " ";
        if(channel.isOperator(*it))
            names += "@";
        names += (*it)->getNickname();
    }
    sendReply(client, "353", "= " + channel.getName() + " :" + names);
    sendReply(client, "366", channel.getName() + " :End of /NAMES list");
}

void  Server::handleJoin(Client& client, const std::vector<std::string>& params)
{
    if(params.empty())
    {
        sendReply(client, "461", "JOIN :Not enough parameters");
        return;
    }

    std::vector<std::string>  names = split(params[0], ',');
    std::vector<std::string>  keys = params.size() > 1 ? split(params[1], ',') : std::vector<std::string>();

    for(size_t i = 0; i < names.size(); i++)
    {
        const std::string&  name = names[i];
        std::string         key = i < keys.size() ? keys[i] : "";

        if(name.empty() || (name[0] != '#' && name[0] != '&'))
        {
            sendReply(client, "403", name + " :No such channel");
            continue;
        }

        std::map<std::string, Channel*>::iterator  it = _channels.find(name);
        Channel*                                   channel;
        bool                                       created = (it == _channels.end());

        if(created)
        {
            channel = new Channel(name);
            _channels[name] = channel;
        }
        else
            channel = it->second;

        if(channel->hasMember(&client))
            continue;

        if(created == false)
        {
            if(channel->isInviteOnly() && channel->isInvited(&client) == false)
            {
                sendReply(client, "473", name + " :Cannot join channel (+i)");
                continue;
            }
            if(channel->hasKey() && key != channel->getKey())
            {
                sendReply(client, "475", name + " :Cannot join channel (+k)");
                continue;
            }
            if(channel->hasLimit() && channel->size() >= channel->getLimit())
            {
                sendReply(client, "471", name + " :Cannot join channel (+l)");
                continue;
            }
        }

        channel->addMember(&client);
        channel->removeInvite(&client);
        if(created)
            channel->addOperator(&client);

        broadcastToChannel(*channel, ":" + client.getPrefix() + " JOIN " + name + "\r\n", NULL);

        if(channel->getTopic().empty() == false)
            sendReply(client, "332", name + " :" + channel->getTopic());
        sendNames(client, *channel);
    }
}

void  Server::handlePart(Client& client, const std::vector<std::string>& params)
{
    if(params.empty())
    {
        sendReply(client, "461", "PART :Not enough parameters");
        return;
    }

    std::vector<std::string>  names = split(params[0], ',');
    std::string               reason = params.size() > 1 ? params[1] : "";

    for(size_t i = 0; i < names.size(); i++)
    {
        const std::string&                         name = names[i];
        std::map<std::string, Channel*>::iterator  it = _channels.find(name);

        if(it == _channels.end())
        {
            sendReply(client, "403", name + " :No such channel");
            continue;
        }
        Channel*  channel = it->second;
        if(channel->hasMember(&client) == false)
        {
            sendReply(client, "442", name + " :You're not on that channel");
            continue;
        }

        std::string  msg = ":" + client.getPrefix() + " PART " + name;
        if(reason.empty() == false)
            msg += " :" + reason;
        msg += "\r\n";
        broadcastToChannel(*channel, msg, NULL);

        channel->removeMember(&client);
        if(channel->isEmpty())
        {
            delete channel;
            _channels.erase(it);
        }
    }
}
