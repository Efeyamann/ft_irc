NAME		= ircserv

CXX			= c++
CXXFLAGS	= -Wall -Wextra -Werror -std=c++98

SRCS		= rak00_main.cpp rak01_Server.cpp rak02_Server_run.cpp rak03_Server_handlePoll.cpp \
			  rak03_Server_poll_utils.cpp rak02_Client.cpp rak04_Server_execute.cpp \
			  rak04_Server_execute_utils.cpp \
			  es00_CmdAuth.cpp es01_Channel.cpp es02_CmdChannel.cpp es03_CmdOperator.cpp \
			  es04_CmdMode.cpp
OBJS		= $(SRCS:.cpp=.o)
HEADERS		= rak01_Server.hpp rak02_Client.hpp es01_Channel.hpp

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

%.o: %.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
