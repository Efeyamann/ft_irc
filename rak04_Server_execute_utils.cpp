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




// ---------------------------------------------------------------- command routing

static size_t skipSpaces(const std::string& line, size_t i)
{
	while (i < line.size() && line[i] == ' ')
		i++;
	return (i);
}





// parses one complete IRC line extracted from client.inbuf (after '\r\n' framing in readClient)
// RFC 1459 format: "[:prefix] COMMAND param param :trailing param with spaces"
// once a ':' appears after the command, the rest of the line is kept as a single parameter
void parseLine(const std::string& line, std::string& cmd, std::vector<std::string>& params)
{
	if (line.empty() == true) //isEmpty
		return ;

	size_t i;
	size_t end;
	std::string token;

	i = 0;
	if (line[0] == ':')
		i = line.find(' ');

	while (i != std::string::npos && i < line.size())
	{
		if (skipSpaces(line, i) >= line.size())
			break ;
		if (cmd.empty() == false && line[i] == ':')
		{
			params.push_back(line.substr(i + 1));
			break;
		}
		end = line.find(' ', i);
		if (end == std::string::npos)
			token = line.substr(i);
		else
			token = line.substr(i, end - i);
		if (cmd.empty())
			cmd = toUpper(token);
		else
			params.push_back(token);
		i = end;
	}
}





