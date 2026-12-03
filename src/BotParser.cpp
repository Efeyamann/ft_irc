/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   BotParser.cpp                                      :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tgozpina <tgozpina@student.42istanbul.c    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/15 04:30:40 by tgozpina          #+#    #+#             */
/*   Updated: 2026/12/03 12:46:14 by tgozpina         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../include/Bot.hpp"
#include <cctype>

std::string	Bot::toLower_(std::string text) {
	for (size_t i = 0; i < text.size(); ++i)
		text[i] = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i])));
	return text;
}

std::string	Bot::toUpper_(std::string text) {
	for (size_t i = 0; i < text.size(); ++i)
		text[i] = static_cast<char>(std::toupper(static_cast<unsigned char>(text[i])));
	return text;
}

bool	Bot::isValidToken_(const std::string& token) {
	if (token.empty() || token[0] == ':')
		return false;
	for (size_t i = 0; i < token.size(); ++i) {
		unsigned char c = static_cast<unsigned char>(token[i]);
		if (c <= 0x20 || c == 0x7f || c == ',')
			return false;
	}
	return true;
}

Bot::Message	Bot::parseLine_(const std::string& line) {
	Message message;
	size_t pos = line.find_first_not_of(' ');
	if (pos == std::string::npos)
		return message;

	if (line[pos] == ':') {
		size_t end = line.find(' ', pos);
		if (end == std::string::npos)
			return message;
		message.prefix = line.substr(pos + 1, end - pos - 1);
		pos = line.find_first_not_of(' ', end);
	}
	if (pos == std::string::npos)
		return message;

	size_t end = line.find(' ', pos);
	message.command = toUpper_(line.substr(pos, end - pos));
	pos = end;
	while (pos != std::string::npos) {
		pos = line.find_first_not_of(' ', pos);
		if (pos == std::string::npos)
			break;
		if (line[pos] == ':') {
			message.params.push_back(line.substr(pos + 1));
			break;
		}
		end = line.find(' ', pos);
		message.params.push_back(line.substr(pos, end - pos));
		pos = end;
	}
	return message;
}

std::string	Bot::parseNickname_(const std::string& prefix) {
	return prefix.substr(0, prefix.find('!'));
}
