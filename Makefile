NAME		= ircserv

CXX			= c++
CXXFLAGS	= -Wall -Wextra -Werror -std=c++98

SRCS		= rak_main.cpp rak_Server.cpp rak_Client.cpp rak_Execute.cpp rak_Session.cpp es_CmdAuth.cpp es_CmdChannel.cpp es_CmdOperator.cpp es_Channel.cpp
OBJS		= $(SRCS:.cpp=.o)
HEADERS		= rak_Server.hpp rak_Client.hpp es_Channel.hpp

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
