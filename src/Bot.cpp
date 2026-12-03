/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Bot.cpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tgozpina <tgozpina@student.42istanbul.c    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/13 12:30:25 by tgozpina          #+#    #+#             */
/*   Updated: 2026/12/03 14:35:30 by tgozpina         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../include/Bot.hpp"
#include "../include/Macro.hpp"
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

// Parameterized constructor
Bot::Bot(const std::string& host, int port, const std::string& password,
		 const std::string& nickname, const std::string& channel) : 
		 									fd_(-1),
											nickname_(nickname),
											channel_(channel),
											skip_line_(false),
											registered_(false),
											joined_(false),
											started_at_(std::time(NULL)) {
	queue_("PASS :" + password);
	queue_("NICK " + nickname_);
	queue_("USER ircbot 0 * :ft_irc Bot");
	connect_(host, port);
}

// Destructor
Bot::~Bot() {
	if (fd_ >= 0)
		close(fd_);
}

// Private member functions

void	Bot::queue_(const std::string& line) {
	if (line.size() > kMaxOutputLine || line.find_first_of("\r\n") != std::string::npos
		|| line.find('\0') != std::string::npos)
		throw std::runtime_error("Invalid outgoing IRC line.");
	if (outbuf_.size() + line.size() + 2 > kMaxOutbuf)
		throw std::runtime_error("Bot send queue exceeded.");
	outbuf_ += line + "\r\n";
}

void	Bot::handleReply_(const std::string& target, const std::string& text) {
	if (!isValidToken_(target))
		return;
	const std::string prefix = "PRIVMSG " + target + " :";
	if (prefix.size() >= kMaxOutputLine)
		return;
	queue_(prefix + text.substr(0, kMaxOutputLine - prefix.size()));
}

void	Bot::handlePrivmsg_(const Message& message) {
	if (message.params.size() < 2)
		return;

	const std::string sender = parseNickname_(message.prefix);
	const std::string& target = message.params[0];
	const std::string& text = message.params[1];
	const bool in_channel = joined_ && toLower_(target) == toLower_(channel_);
	const bool is_private = toLower_(target) == toLower_(nickname_);

	if (!in_channel && !is_private)
		return;
	if (!isValidToken_(sender))
		return;
	if (toLower_(sender) == toLower_(nickname_))
		return;
	if (text.empty() || text[0] != '!')
		return;
	handleReply_(in_channel ? channel_ : sender, executeCommand_(text, sender));
}

void	Bot::handleMessage_(const Message& message) {
	const std::string& command = message.command;
	const std::vector<std::string>& params = message.params;
	const std::string sender = parseNickname_(message.prefix);

	if (command == "PING" && !params.empty()) {
		queue_("PONG :" + params.back());
		return;
	}
	if (command == "ERROR" || command == ERR_PASSWDMISMATCH || command == ERR_YOUREBANNEDCREEP
		|| command == ERR_ERRONEUSNICKNAME || command == ERR_NICKNAMEINUSE || command == ERR_NICKCOLLISION
		|| command == ERR_NONICKNAMEGIVEN || command == ERR_ALREADYREGISTRED)
		throw std::runtime_error("IRC registration or connection rejected (" + command + ").");
	if (command == RPL_WELCOME && !registered_) {
		registered_ = true;
		if (!params.empty() && isValidToken_(params[0]))
			nickname_ = params[0];
		queue_("JOIN " + channel_);
		return;
	}
	if (!registered_)
		return;

	if (command == "JOIN" && !params.empty()
		&& toLower_(params[0]) == toLower_(channel_)) {
		if (toLower_(sender) == toLower_(nickname_)) {
			joined_ = true;
			std::cout << BOLD YELLOW "Bot joined " << CYAN << channel_ << YELLOW " as " << GREEN << nickname_ << RESET "\n";
			handleReply_(channel_, IRC_BOLD IRC_YELLOW "Hello! Type " IRC_ORANGE "!help" IRC_YELLOW " to see my commands." IRC_RESET);
		} else if (joined_ && isValidToken_(sender)) {
			handleReply_(channel_, IRC_BOLD IRC_YELLOW "Welcome to " IRC_CYAN + channel_ + IRC_YELLOW", " IRC_LIGHT_GREEN+ sender + IRC_YELLOW"!" IRC_RESET);
		}
	} else if (command == "KICK" && params.size() >= 2
		&& toLower_(params[0]) == toLower_(channel_)
		&& toLower_(params[1]) == toLower_(nickname_)) {
		joined_ = false;
		std::cerr << BOLD RED "Bot was kicked from " << CYAN << channel_ << RED << "." RESET "\n";
	} else if (command == "NICK" && !params.empty()
		&& toLower_(sender) == toLower_(nickname_) && isValidToken_(params[0])) {
		nickname_ = params[0];
	} else if (command == "PRIVMSG") {
		handlePrivmsg_(message);
	} else if (command == ERR_NOSUCHCHANNEL || command == ERR_TOOMANYCHANNELS || command == ERR_CHANNELISFULL
		|| command == ERR_INVITEONLYCHAN || command == ERR_BANNEDFROMCHAN
		|| command == ERR_BADCHANNELKEY || command == ERR_BADCHANMASK) {
		if (!joined_ && params.size() >= 2 && toLower_(params[1]) == toLower_(channel_))
			throw std::runtime_error("Unable to join " + channel_ + " (" + command + ").");
	}
}
