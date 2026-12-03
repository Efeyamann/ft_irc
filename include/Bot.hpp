/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Bot.hpp                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tgozpina <tgozpina@student.42istanbul.c    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/13 01:31:30 by tgozpina          #+#    #+#             */
/*   Updated: 2026/12/03 14:35:30 by tgozpina         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef BOT_HPP
# define BOT_HPP

// Headers
# include <cstddef>
# include <ctime>
# include <string>
# include <vector>

// Classes
class Bot {
public:
	Bot(const std::string& host,
		int port,
		const std::string& password,
		const std::string& nickname,
		const std::string& channel);
	~Bot();

	void							run();
	static int						start(int argc, char** argv);

private:
	Bot(const Bot& other);
	Bot&	operator=(const Bot& rhs);

	struct Message {
		std::string					prefix;
		std::string					command;
		std::vector<std::string>	params;
	};

	static const size_t				kReadSize = 4096;
	static const size_t				kMaxInputLine = 4096;
	static const size_t				kMaxOutputLine = 510;
	static const size_t				kMaxOutbuf = 65536;
	static const int				kPollTimeout = 1000;
	static const int				kRegistrationTimeout = 15;

	int								fd_;
	std::string						nickname_;
	std::string						channel_;
	std::string						inbuf_;
	std::string						outbuf_;
	bool							skip_line_;
	bool							registered_;
	bool							joined_;
	std::time_t						started_at_;

	void							connect_(const std::string& host, int port);
	void							queue_(const std::string& line);
	void							handleReply_(const std::string& target, const std::string& text);
	void							handlePrivmsg_(const Message& message);
	void							handleMessage_(const Message& message);
	void							processLines_();
	void							read_();
	void							write_();
	std::string						executeCommand_(const std::string& text, const std::string& sender) const;

	static std::string				toLower_(std::string text);
	static std::string				toUpper_(std::string text);
	static bool						isValidToken_(const std::string& token);
	static Message					parseLine_(const std::string& line);
	static std::string				parseNickname_(const std::string& prefix);
};

#endif
