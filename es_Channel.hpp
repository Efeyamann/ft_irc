#ifndef CHANNEL_HPP
#define CHANNEL_HPP

#include <set>
#include <string>
#include "rak_Client.hpp"

class Channel
{
public:
	explicit Channel(const std::string &name);

	std::string			name;
	std::string			topic;
	std::string			key;			// empty = no +k
	size_t				limit;			// 0 = no +l
	bool				inviteOnly;		// +i
	bool				topicRestricted;// +t
	std::set<Client *>	members;
	std::set<Client *>	operators;
	std::set<Client *>	invited;

	bool		has(Client *c) const;
	bool		isOp(Client *c) const;
	void		remove(Client *c);
	void		broadcast(const std::string &msg, Client *except = NULL);
	std::string	namesList() const;
	std::string	modeString() const;
};

#endif
