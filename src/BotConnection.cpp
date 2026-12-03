/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   BotConnection.cpp                                  :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tgozpina <tgozpina@student.42istanbul.c    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/16 03:30:35 by tgozpina          #+#    #+#             */
/*   Updated: 2026/12/03 14:35:30 by tgozpina         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "Bot.hpp"
#include <arpa/inet.h>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <iostream>
#include <poll.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

extern volatile sig_atomic_t g_stop;

void	Bot::run() {
	while (!g_stop) {
		if (!registered_
			&& std::difftime(std::time(NULL), started_at_) >= kRegistrationTimeout)
			throw std::runtime_error("IRC registration timed out.");

		struct pollfd pfd;
		pfd.fd = fd_;
		pfd.events = POLLIN;
		if (!outbuf_.empty())
			pfd.events |= POLLOUT;
		pfd.revents = 0;

		int ready = poll(&pfd, 1, kPollTimeout);
		if (g_stop)
			break;
		if (ready < 0) {
			if (errno == EINTR)
				continue;
			throw std::runtime_error("poll() failed.");
		}
		if (ready == 0)
			continue;
		if (pfd.revents & (POLLERR | POLLNVAL))
			throw std::runtime_error("IRC connection failed.");
		if (pfd.revents & POLLIN)
			read_();
		if (pfd.revents & POLLHUP)
			throw std::runtime_error("IRC connection closed.");
		if ((pfd.revents & POLLOUT) && !outbuf_.empty())
			write_();
	}
}

void	Bot::connect_(const std::string& host, int port) {
	struct sockaddr_in address = {};
	address.sin_family = AF_INET;
	address.sin_port = htons(static_cast<unsigned short>(port));
	address.sin_addr.s_addr = inet_addr(host.c_str());
	if (address.sin_addr.s_addr == INADDR_NONE)
		throw std::runtime_error("Expected a numeric IPv4 address.");

	int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (fd < 0)
		throw std::runtime_error("socket() failed.");
	if (fcntl(fd, F_SETFL, O_NONBLOCK) < 0) {
		close(fd);
		throw std::runtime_error("fcntl() failed.");
	}
	if (connect(fd, reinterpret_cast<struct sockaddr*>(&address), sizeof(address)) < 0
		&& errno != EINPROGRESS) {
		close(fd);
		throw std::runtime_error("connect() failed.");
	}
	fd_ = fd;
}

void	Bot::processLines_() {
	size_t start = 0;
	while (start < inbuf_.size()) {
		size_t end = inbuf_.find('\n', start);
		if (end == std::string::npos) {
			if (skip_line_ || inbuf_.size() - start > kMaxInputLine) {
				skip_line_ = true;
				start = inbuf_.size();
			}
			break;
		}
		if (!skip_line_ && end - start <= kMaxInputLine) {
			std::string line = inbuf_.substr(start, end - start);
			if (!line.empty() && line[line.size() - 1] == '\r')
				line.erase(line.size() - 1);
			if (line.find('\r') == std::string::npos && line.find('\0') == std::string::npos)
				handleMessage_(parseLine_(line));
		}
		skip_line_ = false;
		start = end + 1;
	}
	inbuf_.erase(0, start);
}

void	Bot::read_() {
	char buffer[kReadSize];
	ssize_t bytes_read = recv(fd_, buffer, sizeof(buffer), 0);
	if (bytes_read <= 0)
		throw std::runtime_error("IRC connection closed or recv() failed.");
	inbuf_.append(buffer, static_cast<size_t>(bytes_read));
	processLines_();
}

void	Bot::write_() {
	ssize_t bytes_sent = send(fd_, outbuf_.data(), outbuf_.size(), 0);
	if (bytes_sent <= 0)
		throw std::runtime_error("send() failed.");
	outbuf_.erase(0, static_cast<size_t>(bytes_sent));
}
