/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   BotStarter.cpp                                     :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tgozpina <tgozpina@student.42istanbul.c    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 09:31:07 by tgozpina          #+#    #+#             */
/*   Updated: 2026/12/03 11:35:21 by tgozpina         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../include/Bot.hpp"
#include "../include/Macro.hpp"
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <iostream>

extern volatile sig_atomic_t g_stop;

static void	handleSignal(int signum) {
	(void)signum;
	g_stop = 1;
}

static bool	isValidPort(const std::string& port_str) {
	if (port_str.empty() || port_str.size() > 5)
		return false;
	for (size_t i = 0; i < port_str.size(); ++i) {
		if (!std::isdigit(static_cast<unsigned char>(port_str[i])))
			return false;
	}
	int port = std::atoi(port_str.c_str());
	return port >= 1 && port <= 65535;
}

static bool	isValidChannel(const std::string& channel) {
	if (channel.size() < 2 || channel.size() > 50)
		return false;
	if (channel[0] != '#' && channel[0] != '&')
		return false;
	for (size_t i = 1; i < channel.size(); ++i) {
		unsigned char c = static_cast<unsigned char>(channel[i]);
		if (c <= 0x20 || c == 0x7f || c == ',')
			return false;
	}
	return true;
}

static bool	isValidPassword(const std::string& password) {
	if (password.empty() || password.size() > 504)
		return false;
	for (size_t i = 0; i < password.size(); ++i) {
		unsigned char c = static_cast<unsigned char>(password[i]);
		if (c <= 0x20 || c == 0x7f)
			return false;
	}
	return true;
}

static bool	isValidNickname(const std::string& nickname) {
	const std::string kSpecialChars = "[]\\`_^{|}";
	if (nickname.empty() || nickname.size() > 30)
		return false;
	for (size_t i = 0; i < nickname.size(); ++i) {
		unsigned char c = static_cast<unsigned char>(nickname[i]);
		if (std::isalpha(c) || kSpecialChars.find(nickname[i]) != std::string::npos)
			continue;
		if (i != 0 && (std::isdigit(c) || c == '-'))
			continue;
		return false;
	}
	return true;
}

static void	displayUsage(const char* name) {
	std::cerr << BOLD YELLOW "Usage: " << name << " <IPv4> <port> <password> [nickname] [channel]" RESET "\n";
}

int	Bot::start(int argc, char** argv) {
	std::string nickname = "ircbot";
	std::string channel = "#channel";

	if (argc < 4 || argc > 6 || !isValidPort(argv[2]) || !isValidPassword(argv[3])) {
		displayUsage(argv[0]);
		return 1;
	}
	int port = std::atoi(argv[2]);
	
	if (argc >= 5)
		nickname = argv[4];
	if (argc >= 6)
		channel = argv[5];
	if (!isValidNickname(nickname) || !isValidChannel(channel)) {
		displayUsage(argv[0]);
		return 1;
	}

	std::signal(SIGINT, handleSignal);
	std::signal(SIGQUIT, handleSignal);
	std::signal(SIGTERM, handleSignal);
	std::signal(SIGPIPE, SIG_IGN);
	std::srand(static_cast<unsigned int>(std::time(NULL)));
	
	try {
		Bot bot(argv[1], port, argv[3], nickname, channel);
		bot.run();
	} catch (const std::exception& err) {
		std::cerr << BOLD RED "Error: " << err.what() << RESET "\n";
		return 1;
	}
	std::cout << BOLD YELLOW "Bot stopped." RESET "\n";
	return 0;
}
