#ifndef ES01_CHANNEL_HPP
#define ES01_CHANNEL_HPP

#include <set>
#include <string>
#include "rak02_Client.hpp"

// represents one IRC channel, its membership/operator/invite sets, and active channel modes
class Channel
{
	private:
		// channels are heap-allocated and uniquely owned by Server::_channels
		Channel(const Channel& other);
		Channel& operator=(const Channel& other);

	public:
		std::string			name;
		std::string			topic;
		std::string			key;				// empty means +k is not active
		size_t				limit;				// 0 means +l is not active
		bool				inviteOnly;			// +i
		bool				topicRestricted;	// +t
		std::set<Client*>	members;
		std::set<Client*>	operators;
		std::set<Client*>	invited;

		explicit Channel(const std::string& channelName);
		~Channel(void);

		bool		has(Client* c) const;
		bool		isOp(Client* c) const;
		bool		isInvited(Client* c) const;
		bool		isEmpty(void) const;
		void		addMember(Client* c);
		void		remove(Client* c);
		void		invite(Client* c);
		void		grantOp(Client* c);
		void		revokeOp(Client* c);
		void		broadcast(const std::string& msg, Client* except = NULL);
		std::string	namesList(void) const;
		std::string	modeString(void) const;
};

#endif
