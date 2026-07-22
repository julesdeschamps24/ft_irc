#include "Channel.hpp"
#include <sstream>

Channel::Channel()
    : _inviteOnly(false), _topicRestricted(false), _hasKey(false),
      _hasLimit(false), _limit(0)
{}

Channel::Channel(const std::string& name)
    : _name(name), _inviteOnly(false), _topicRestricted(false),
      _hasKey(false), _hasLimit(false), _limit(0)
{}

Channel::Channel(const Channel& copy)
{
    *this = copy;
}

Channel& Channel::operator=(const Channel& other)
{
    if(this != &other)
    {
        _name = other._name;
        _topic = other._topic;
        _members = other._members;
        _operators = other._operators;
        _invited = other._invited;
        _inviteOnly = other._inviteOnly;
        _topicRestricted = other._topicRestricted;
        _hasKey = other._hasKey;
        _key = other._key;
        _hasLimit = other._hasLimit;
        _limit = other._limit;
    }
    return(*this);
}

Channel::~Channel() {}

const std::string&  Channel::getName() const
{
    return(_name);
}

const std::string&  Channel::getTopic() const
{
    return(_topic);
}

void  Channel::setTopic(const std::string& topic)
{
    _topic = topic;
}

void  Channel::addMember(Client* client)
{
    _members.insert(client);
}

void  Channel::removeMember(Client* client)
{
    _members.erase(client);
    _operators.erase(client);
    _invited.erase(client);
}

bool  Channel::hasMember(Client* client) const
{
    return(_members.find(client) != _members.end());
}

bool  Channel::isEmpty() const
{
    return(_members.empty());
}

size_t  Channel::size() const
{
    return(_members.size());
}

const std::set<Client*>&  Channel::getMembers() const
{
    return(_members);
}

void  Channel::addOperator(Client* client)
{
    _operators.insert(client);
}

void  Channel::removeOperator(Client* client)
{
    _operators.erase(client);
}

bool  Channel::isOperator(Client* client) const
{
    return(_operators.find(client) != _operators.end());
}

void  Channel::invite(Client* client)
{
    _invited.insert(client);
}

void  Channel::removeInvite(Client* client)
{
    _invited.erase(client);
}

bool  Channel::isInvited(Client* client) const
{
    return(_invited.find(client) != _invited.end());
}

bool  Channel::isInviteOnly() const
{
    return(_inviteOnly);
}

void  Channel::setInviteOnly(bool value)
{
    _inviteOnly = value;
}

bool  Channel::isTopicRestricted() const
{
    return(_topicRestricted);
}

void  Channel::setTopicRestricted(bool value)
{
    _topicRestricted = value;
}

bool  Channel::hasKey() const
{
    return(_hasKey);
}

const std::string&  Channel::getKey() const
{
    return(_key);
}

void  Channel::setKey(const std::string& key)
{
    _key = key;
    _hasKey = true;
}

void  Channel::removeKey()
{
    _key.clear();
    _hasKey = false;
}

bool  Channel::hasLimit() const
{
    return(_hasLimit);
}

size_t  Channel::getLimit() const
{
    return(_limit);
}

void  Channel::setLimit(size_t limit)
{
    _limit = limit;
    _hasLimit = true;
}

void  Channel::removeLimit()
{
    _limit = 0;
    _hasLimit = false;
}

std::string  Channel::getModeString() const
{
    std::string  modes = "+";
    std::string  args;

    if(_inviteOnly)
        modes += "i";
    if(_topicRestricted)
        modes += "t";
    if(_hasKey)
    {
        modes += "k";
        args += " " + _key;
    }
    if(_hasLimit)
    {
        std::ostringstream  oss;
        oss << _limit;
        modes += "l";
        args += " " + oss.str();
    }
    return(modes + args);
}
