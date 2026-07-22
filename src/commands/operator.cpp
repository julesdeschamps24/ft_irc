#include "Server.hpp"
#include <sstream>

static void  appendMode(std::string& modes, char& curSign, char sign, char c)
{
    if(curSign != sign)
    {
        modes += sign;
        curSign = sign;
    }
    modes += c;
}

void  Server::handleKick(Client& client, const std::vector<std::string>& params)
{
    if(params.size() < 2)
    {
        sendReply(client, "461", "KICK :Not enough parameters");
        return;
    }

    const std::string&                         name = params[0];
    std::map<std::string, Channel*>::iterator  it = _channels.find(name);
    if(it == _channels.end())
    {
        sendReply(client, "403", name + " :No such channel");
        return;
    }
    Channel*  channel = it->second;
    if(channel->hasMember(&client) == false)
    {
        sendReply(client, "442", name + " :You're not on that channel");
        return;
    }
    if(channel->isOperator(&client) == false)
    {
        sendReply(client, "482", name + " :You're not channel operator");
        return;
    }
    Client*  target = findClientByNickname(params[1]);
    if(target == NULL || channel->hasMember(target) == false)
    {
        sendReply(client, "441", params[1] + " " + name + " :They aren't on that channel");
        return;
    }

    std::string  reason = params.size() > 2 ? params[2] : client.getNickname();
    broadcastToChannel(*channel, ":" + client.getPrefix() + " KICK " + name + " "
        + target->getNickname() + " :" + reason + "\r\n", NULL);

    channel->removeMember(target);
    if(channel->isEmpty())
    {
        delete channel;
        _channels.erase(it);
    }
}

void  Server::handleInvite(Client& client, const std::vector<std::string>& params)
{
    if(params.size() < 2)
    {
        sendReply(client, "461", "INVITE :Not enough parameters");
        return;
    }

    const std::string&                         name = params[1];
    std::map<std::string, Channel*>::iterator  it = _channels.find(name);
    if(it == _channels.end())
    {
        sendReply(client, "403", name + " :No such channel");
        return;
    }
    Channel*  channel = it->second;
    if(channel->hasMember(&client) == false)
    {
        sendReply(client, "442", name + " :You're not on that channel");
        return;
    }
    if(channel->isInviteOnly() && channel->isOperator(&client) == false)
    {
        sendReply(client, "482", name + " :You're not channel operator");
        return;
    }
    Client*  target = findClientByNickname(params[0]);
    if(target == NULL)
    {
        sendReply(client, "401", params[0] + " :No such nick/channel");
        return;
    }
    if(channel->hasMember(target))
    {
        sendReply(client, "443", target->getNickname() + " " + name + " :is already on channel");
        return;
    }

    channel->invite(target);
    sendReply(client, "341", target->getNickname() + " " + name);
    sendToClient(*target, ":" + client.getPrefix() + " INVITE " + target->getNickname() + " :" + name + "\r\n");
}

void  Server::handleTopic(Client& client, const std::vector<std::string>& params)
{
    if(params.empty())
    {
        sendReply(client, "461", "TOPIC :Not enough parameters");
        return;
    }

    const std::string&                         name = params[0];
    std::map<std::string, Channel*>::iterator  it = _channels.find(name);
    if(it == _channels.end())
    {
        sendReply(client, "403", name + " :No such channel");
        return;
    }
    Channel*  channel = it->second;
    if(channel->hasMember(&client) == false)
    {
        sendReply(client, "442", name + " :You're not on that channel");
        return;
    }

    if(params.size() < 2)
    {
        if(channel->getTopic().empty())
            sendReply(client, "331", name + " :No topic is set");
        else
            sendReply(client, "332", name + " :" + channel->getTopic());
        return;
    }

    if(channel->isTopicRestricted() && channel->isOperator(&client) == false)
    {
        sendReply(client, "482", name + " :You're not channel operator");
        return;
    }
    channel->setTopic(params[1]);
    broadcastToChannel(*channel, ":" + client.getPrefix() + " TOPIC " + name + " :" + params[1] + "\r\n", NULL);
}

void  Server::handleMode(Client& client, const std::vector<std::string>& params)
{
    if(params.empty())
    {
        sendReply(client, "461", "MODE :Not enough parameters");
        return;
    }

    const std::string&  target = params[0];
    if(target.empty() == false && target[0] != '#' && target[0] != '&')
    {
        if(findClientByNickname(target) == &client)
            sendReply(client, "221", "+");
        return;
    }

    std::map<std::string, Channel*>::iterator  it = _channels.find(target);
    if(it == _channels.end())
    {
        sendReply(client, "403", target + " :No such channel");
        return;
    }
    Channel*  channel = it->second;

    if(params.size() < 2)
    {
        sendReply(client, "324", target + " " + channel->getModeString());
        return;
    }
    if(channel->isOperator(&client) == false)
    {
        sendReply(client, "482", target + " :You're not channel operator");
        return;
    }
    applyChannelModes(client, *channel, params);
}

void  Server::applyChannelModes(Client& client, Channel& channel, const std::vector<std::string>& params)
{
    const std::string&  modes = params[1];
    size_t              argIdx = 2;
    char                sign = '+';
    char                curSign = 0;
    std::string         applied;
    std::string         appliedArgs;

    for(size_t i = 0; i < modes.size(); i++)
    {
        char  c = modes[i];

        if(c == '+' || c == '-')
        {
            sign = c;
            continue;
        }
        if(c == 'i')
        {
            channel.setInviteOnly(sign == '+');
            appendMode(applied, curSign, sign, c);
        }
        else if(c == 't')
        {
            channel.setTopicRestricted(sign == '+');
            appendMode(applied, curSign, sign, c);
        }
        else if(c == 'k')
        {
            if(sign == '+')
            {
                if(argIdx >= params.size())
                {
                    sendReply(client, "461", "MODE :Not enough parameters");
                    continue;
                }
                channel.setKey(params[argIdx]);
                appendMode(applied, curSign, sign, c);
                appliedArgs += " " + params[argIdx];
                argIdx++;
            }
            else
            {
                channel.removeKey();
                appendMode(applied, curSign, sign, c);
            }
        }
        else if(c == 'l')
        {
            if(sign == '+')
            {
                if(argIdx >= params.size())
                {
                    sendReply(client, "461", "MODE :Not enough parameters");
                    continue;
                }
                std::istringstream  iss(params[argIdx]);
                long                limit = 0;
                iss >> limit;
                if(iss.fail() == false && limit > 0)
                {
                    channel.setLimit(static_cast<size_t>(limit));
                    appendMode(applied, curSign, sign, c);
                    appliedArgs += " " + params[argIdx];
                }
                argIdx++;
            }
            else
            {
                channel.removeLimit();
                appendMode(applied, curSign, sign, c);
            }
        }
        else if(c == 'o')
        {
            if(argIdx >= params.size())
            {
                sendReply(client, "461", "MODE :Not enough parameters");
                continue;
            }
            Client*  member = findClientByNickname(params[argIdx]);
            if(member == NULL || channel.hasMember(member) == false)
                sendReply(client, "441", params[argIdx] + " " + channel.getName() + " :They aren't on that channel");
            else
            {
                if(sign == '+')
                    channel.addOperator(member);
                else
                    channel.removeOperator(member);
                appendMode(applied, curSign, sign, c);
                appliedArgs += " " + member->getNickname();
            }
            argIdx++;
        }
        else
            sendReply(client, "472", std::string(1, c) + " :is unknown mode char to me");
    }

    if(applied.empty() == false)
        broadcastToChannel(channel, ":" + client.getPrefix() + " MODE " + channel.getName()
            + " " + applied + appliedArgs + "\r\n", NULL);
}
