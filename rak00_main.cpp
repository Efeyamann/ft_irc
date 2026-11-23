#include "rak01_Server.hpp"
#include <cctype>
#include <csignal>
#include <cstdlib>
#include <iostream>

volatile sig_atomic_t g_stop = 0;

// signal handlers run asynchronously, so only flipping a sig_atomic_t flag is safe here
static void handleSignal(int signum)
{
	(void)signum;
	g_stop = 1;
}

// SIGINT/SIGQUIT/SIGTERM trigger a clean shutdown by interrupting poll() and setting g_stop
// SIGPIPE is ignored so writing to a client socket whose peer already disconnected returns -1 instead of killing the process
static void setupSignals(void)
{
	std::signal(SIGINT, handleSignal);
	std::signal(SIGQUIT, handleSignal);
	std::signal(SIGTERM, handleSignal);
	// a client vanishing mid-send must not kill the server
	std::signal(SIGPIPE, SIG_IGN);
}

// a port is not a physical interface; it is a software-level 16-bit identifier in the TCP header
// that the OS uses to route packets to the right process (16 bits => 0..65535, 0 means OS picks one)
// privileged ports (< 1024) are still valid port numbers; if non-root tries them, bind() rejects it later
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

// IRC is a line-based protocol where spaces split parameters and \r\n ends a command
// a password with whitespace would break PASS parsing and prevent clients from authenticating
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
		std::cerr << "Error: port must be a number between 1 and 65535" << std::endl;
		return (false);
	}
	if (isValidPassword(argv[2]) == false)
	{
		std::cerr << "Error: password must be non-empty and contain no whitespace" << std::endl;
		return (false);
	}
	return (true);
}

int main(int argc, char **argv)
{
	int port;
	std::string password;

	if (validateArgs(argc, argv) == false)
		return (1);

	port = std::atoi(argv[1]);
	password = argv[2];

	setupSignals();

	// Server constructor opens and binds the socket, and constructors cannot return error codes
	// if setup fails or something like std::bad_alloc happens during run(), catching it here
	// prevents a crash (std::terminate) and lets ~Server() clean up open fds and memory automatically
	// without try/catch we would have to pass error flags around and clean up the Server manually
	try
	{
		Server server(port, password);
		server.run();
	}
	catch (const std::exception& e)
	{
		std::cerr << "Error: " << e.what() << std::endl;
		return (1);
	}

	std::cout << "Server stopped" << std::endl;
	return (0);
}
