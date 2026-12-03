#ifdef FT_IRC_BOT
# include "../include/Bot.hpp"
#else
# include "../include/rak01_Server.hpp"
#endif
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <iostream>

volatile sig_atomic_t g_stop = 0;

#ifndef FT_IRC_BOT

static void handleSignal(int signum)
{
	(void)signum;
	g_stop = 1;
}

static void setupSignals(void) //when a signal arrives kernel stops us forcefully and make us bounce to handleSignal function then let us flow again
{
	std::signal(SIGINT, handleSignal); //ctrlc tohandle
	std::signal(SIGQUIT, handleSignal); /*ctrl\ tohandle */
	std::signal(SIGTERM, handleSignal); //15 tohandle
	std::signal(SIGPIPE, SIG_IGN); //a broken pipe will not stop us
}

static bool isValidPort(const std::string& raw)
{
	size_t i;
	int value;

	if (raw.empty() || raw.size() > 5)
		return (false);

	i = 0;
	while (i < raw.size())
	{
		if (std::isdigit(static_cast<unsigned char>(raw[i])) == 0)
			return (false);
		i++;
	}

	value = std::atoi(raw.c_str());
	if (value < 1 || value > 65535)
		return (false);
	return (true);
}

static bool isValidPassword(const std::string& password)
{
	size_t i;

	if (password.empty())
		return (false);

	i = 0;
	while (i < password.size())
	{
		if (std::isspace(static_cast<unsigned char>(password[i])) != 0)
			return (false);
		i++;
	}
	return (true);
}

static bool validateArgs(int argc, char **argv)
{
	if (argc != 3)
	{
		std::cerr << "Usage: " << argv[0] << " <port> <password>" << std::endl;
		return (false);
	}
	if (isValidPort(argv[1]) == false)
	{
		std::cerr << "Error: port must be a number between 1 and 65535" << std::endl; //tcp stores port numbers in 16 bits
		return (false);
	}
	if (isValidPassword(argv[2]) == false)
	{
		std::cerr << "Error: password must be non-empty and contain no whitespace" << std::endl; //we can only understand one word at a time
		return (false);
	}
	return (true);
}

#endif

int main(int argc, char **argv)
{
#ifdef FT_IRC_BOT
	return Bot::start(argc, argv);
#else
	int port;
	std::string password;

	if (validateArgs(argc, argv) == false)
		return (1);

	port = std::atoi(argv[1]);
	password = argv[2];

	setupSignals();

	try 
	{
		Server server(port, password);
		server.run();
	}
	catch (const std::exception& e)
	{
		std::cerr << "Error: " << e.what() << std::endl;
		return (1);
	} //cannot return in constructors

	std::cout << "Server stopped" << std::endl;
	return (0);
#endif
}
