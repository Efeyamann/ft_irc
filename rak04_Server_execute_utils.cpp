#include "rak01_Server.hpp"
#include <cctype>

static std::string toUpper(std::string s)
{
	size_t i;

	i = 0;
	while (i < s.size())
	{
		s[i] = std::toupper(static_cast<unsigned char>(s[i]));
		i++;
	}
	return (s);
}

bool isChannelCommand(const std::string& cmd)
{
	if (cmd == "JOIN" || cmd == "PART" || cmd == "PRIVMSG" || cmd == "NOTICE")
		return (true);
	if (cmd == "KICK" || cmd == "INVITE" || cmd == "TOPIC" || cmd == "MODE" || cmd == "WHO")
		return (true);
	return (false);
}

// ---------------------------------------------------------------- line parsing

static void skipSpaces(const std::string& line, size_t& pos)
{
	while (pos < line.size() && line[pos] == ' ')
		pos++;
}

static std::string readWord(const std::string& line, size_t& pos)
{
	size_t start;

	start = pos;
	while (pos < line.size() && line[pos] != ' ')
		pos++;
	return (line.substr(start, pos - start));
}

static void readPrefix(const std::string& line, size_t& pos, std::string& prefix)
{
	if (pos < line.size() && line[pos] == ':')
	{
		pos++;
		prefix = readWord(line, pos);
	}
}

static void readCommand(const std::string& line, size_t& pos, std::string& command)
{
	skipSpaces(line, pos);
	if (pos < line.size())
		command = toUpper(readWord(line, pos));
}

static void readParams(const std::string& line, size_t& pos, std::vector<std::string>& params)
{
	while (pos < line.size())
	{
		skipSpaces(line, pos);
		if (pos >= line.size())
			break;
		if (line[pos] == ':')
		{
			params.push_back(line.substr(pos + 1));
			break;
		}
		params.push_back(readWord(line, pos));
	}
}

// parses one complete IRC line into Message { prefix, command, params }
// format: "[:prefix] COMMAND param param :trailing param with spaces"
Message parseLine(const std::string& line)
{
	Message msg;
	size_t pos;

	if (line.empty())
		return (msg);

	pos = 0;
	readPrefix(line, pos, msg.prefix);
	readCommand(line, pos, msg.command);
	if (msg.isValid() == false)
		return (msg);
	readParams(line, pos, msg.params);
	return (msg);
}
