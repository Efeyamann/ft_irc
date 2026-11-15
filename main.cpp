#include "Server.hpp"
#include <cstdlib>
#include <iostream>

volatile sig_atomic_t g_stop = 0;

static void onSignal(int)
{
	g_stop = 1;
}

static bool parsePort(const std::string &s, int &port)
{
	if (s.empty() || s.size() > 5 || s.find_first_not_of("0123456789") != std::string::npos)
		return false;
	port = std::atoi(s.c_str());
	return port > 0 && port <= 65535;
}

int main(int argc, char **argv)
{
	if (argc != 3)
	{
		std::cerr << "Usage: " << argv[0] << " <port> <password>" << std::endl;
		return 1;
	}
	int port;
	if (!parsePort(argv[1], port))
	{
		std::cerr << "Error: port must be a number between 1 and 65535" << std::endl;
		return 1;
	}
	std::string password = argv[2];
	if (password.empty() || password.find_first_of(" \t\r\n") != std::string::npos)
	{
		std::cerr << "Error: password must be non-empty and contain no whitespace" << std::endl;
		return 1;
	}

	signal(SIGINT, onSignal);
	signal(SIGQUIT, onSignal);
	signal(SIGTERM, onSignal);
	signal(SIGPIPE, SIG_IGN);	// a client vanishing mid-send must not kill the server

	try
	{
		Server server(port, password);
		server.run();
	}
	catch (const std::exception &e)
	{
		std::cerr << "Error: " << e.what() << std::endl;
		return 1;
	}
	std::cout << "Server stopped" << std::endl;
	return 0;
}
