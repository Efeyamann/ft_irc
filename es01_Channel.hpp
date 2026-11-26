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

		bool		has(Client* client) const;
		bool		isOperator(Client* client) const;
		bool		isInvited(Client* client) const;
		bool		isEmpty(void) const;
		void		addMember(Client* client);
		void		remove(Client* client);
		void		invite(Client* client);
		void		grantOperator(Client* client);
		void		revokeOperator(Client* client);
		void		broadcast(const std::string& message, Client* excludedClient = NULL);
		std::string	namesList(void) const;
		std::string	modeString(bool showKey) const;
};

#endif
