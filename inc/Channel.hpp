#pragma once

#include "Client.hpp"
#include <string>
#include <set>

class Channel
{
    public:
        Channel();
        Channel(const std::string& name);
        Channel(const Channel& copy);
        Channel& operator=(const Channel& other);
        ~Channel();

        const std::string&  getName() const;
        const std::string&  getTopic() const;
        void                setTopic(const std::string& topic);

        void  addMember(Client* client);
        void  removeMember(Client* client);
        bool  hasMember(Client* client) const;
        bool  isEmpty() const;
        size_t                    size() const;
        const std::set<Client*>&  getMembers() const;

        void  addOperator(Client* client);
        void  removeOperator(Client* client);
        bool  isOperator(Client* client) const;

        void  invite(Client* client);
        void  removeInvite(Client* client);
        bool  isInvited(Client* client) const;

        bool  isInviteOnly() const;
        void  setInviteOnly(bool value);
        bool  isTopicRestricted() const;
        void  setTopicRestricted(bool value);
        bool  hasKey() const;
        const std::string&  getKey() const;
        void  setKey(const std::string& key);
        void  removeKey();
        bool  hasLimit() const;
        size_t  getLimit() const;
        void  setLimit(size_t limit);
        void  removeLimit();

        std::string  getModeString() const;

    private:
        std::string        _name;
        std::string        _topic;
        std::set<Client*>  _members;
        std::set<Client*>  _operators;
        std::set<Client*>  _invited;
        bool               _inviteOnly;
        bool               _topicRestricted;
        bool               _hasKey;
        std::string        _key;
        bool               _hasLimit;
        size_t             _limit;
};
