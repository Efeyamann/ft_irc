# ****************************************************************************** #
#																		 	     #
#  █▀▄▀█ ██   █  █▀ ▄███▄   ▄████  ▄█ █     ▄███▄   	    :::      ::::::::    #
#  █ █ █ █ █  █▄█   █▀   ▀  █▀   ▀ ██ █     █▀   ▀  	  :+:      :+:    :+:	 #
#  █ ▄ █ █▄▄█ █▀▄   ██▄▄    █▀▀    ██ █     ██▄▄        +:+ +:+         +:+	     #
#  █   █ █  █ █  █  █▄   ▄▀ █      ▐█ ███▄  █▄   ▄▀   +#+  +:+       +#+		 #
#     █     █   █   ▀███▀    █      ▐     ▀ ▀███▀   +#+#+#+#+#+   +#+			 #
#    ▀     █   ▀              ▀                          #+#    #+#			     #
#    By:  ▀ tgozpina <tgozpina@student.42istanbul.com>  ###   ########.fr		 #
#     								 											 #
# ****************************************************************************** #

#========================================================================#
#                             NAMES & PATHS                              #
#========================================================================#

NAME			:=	ircserv
NAME_BONUS		:=	ircbot

DIR_SRC			:=	./src
DIR_OBJ			:=	./obj
DIR_INC			:=	./include
DIR_BONUS_OBJ	:=	./obj_bonus

SRCS			:=	$(DIR_SRC)/rak00_main.cpp					\
					$(DIR_SRC)/rak01_Server.cpp					\
					$(DIR_SRC)/rak02_Server_run.cpp				\
					$(DIR_SRC)/rak03_Server_handlePoll.cpp		\
					$(DIR_SRC)/rak03_Server_poll_utils.cpp		\
					$(DIR_SRC)/rak02_Client.cpp					\
					$(DIR_SRC)/rak04_Server_execute.cpp			\
					$(DIR_SRC)/rak04_Server_execute_utils.cpp	\
					$(DIR_SRC)/es00_CmdAuth.cpp					\
					$(DIR_SRC)/es01_Channel.cpp					\
					$(DIR_SRC)/es02_CmdChannel.cpp				\
					$(DIR_SRC)/es03_CmdOperator.cpp				\
					$(DIR_SRC)/es04_CmdMode.cpp

SRCS_BONUS		:=	$(DIR_SRC)/rak00_main.cpp					\
					$(DIR_SRC)/Bot.cpp							\
					$(DIR_SRC)/BotCommander.cpp					\
					$(DIR_SRC)/BotConnection.cpp				\
					$(DIR_SRC)/BotParser.cpp					\
					$(DIR_SRC)/BotStarter.cpp

ifeq ($(strip $(SRCS)),)
    $(error No source files found)
endif

OBJS 			:=	$(SRCS:$(DIR_SRC)/%.cpp=$(DIR_OBJ)/%.o)
DEPS			:=	$(OBJS:.o=.d)

OBJS_BONUS		:=	$(SRCS_BONUS:$(DIR_SRC)/%.cpp=$(DIR_BONUS_OBJ)/%.o)
DEPS_BONUS		:=	$(OBJS_BONUS:.o=.d)

vpath %.h $(DIR_INC)
vpath %.hpp $(DIR_INC)
vpath %.cpp $(sort $(dir $(SRCS)))

#========================================================================#
#                             COMMANDS & FLAGS                           #
#========================================================================#

COMPILE				:=	c++ -c
LINK				:=	c++
WFLAGS 				:=	-Wall -Wextra -Werror
WFLAGS_DEV 			=	-Wpedantic											\
						-Wshadow											\
						-Woverloaded-virtual -Wnon-virtual-dtor				\
						-Wconversion -Wsign-conversion -Wsign-compare		\
						-Wfloat-conversion -Wdouble-promotion -Wfloat-equal	\
						-Wtype-limits -Wlogical-op							\
						-Wold-style-cast -Wundef -Wredundant-decls			\
						-Wcast-align -Wcast-qual -Wuseless-cast				\
						-Wduplicated-cond -Wduplicated-branches				\
						-Wswitch-default -Wswitch-enum
STD					:=	-std=c++98
DEPFLAGS			:=	-MMD -MP
DEBUG_FLAGS			:=	-g -O0
VALGRIND_FLAGS		:=	--leak-check=full --show-leak-kinds=all			\
						--track-origins=yes --track-fds=yes				\
						--show-reachable=yes --num-callers=30			\
						--errors-for-leak-kinds=all --error-limit=no 	\
						--read-var-info=yes --undef-value-errors=yes -s	\
						--expensive-definedness-checks=yes
INCLUDES 			:=	-I$(DIR_INC)
CXXFLAGS			:=	$(WFLAGS) $(STD) $(INCLUDES) $(DEPFLAGS)
BUILD_LOG			:=	$(DIR_OBJ)/.build.log
BUILD_LOG_BONUS		:=	$(DIR_BONUS_OBJ)/.build.log
SUBMAKE				:=	$(MAKE) --no-print-directory --silent
RM					:=	rm -rf
ECHO				:=	@echo
MKDIR				:=	@mkdir -p
PRINT				:=	@printf
HIDE_OUTPUT			:=	>/dev/null 2>&1
READ				:=	@read -p
TOTAL_FILES			:=	$(words $(SRCS))
TOTAL_BONUS_FILES	:=	$(words $(SRCS_BONUS))
BAR_WIDTH       	:=	30
THREADS				:=	$(shell nproc 2>/dev/null || echo 4)
HOST				?=	127.0.0.1
PORT				?=	6667
PASSWORD			?=	password
BOT_NICK			?=	ircbot
BOT_CHANNEL			?=	\#channel

#========================================================================#
#                           AUDIO CONFIGURATION                          #
#========================================================================#

SOUND			?=	1
SND_DIR			:=	/home/tgozpina/Music/Sound
SND_DONE		:=	$(SND_DIR)/uhoh.wav
SND_HELP		:=	$(SND_DIR)/beep.wav
SND_RUNSTART	:=	$(SND_DIR)/uhoh.wav
SND_VALEND		:=	$(SND_DIR)/win95.wav

define PLAY_SOUND
@{																\
if [ "$(SOUND)" = "1" ] && [ -f "$(1)" ]; then					\
	if command -v paplay $(HIDE_OUTPUT); then					\
		paplay "$(1)" $(HIDE_OUTPUT) &							\
	elif command -v aplay $(HIDE_OUTPUT); then					\
		aplay "$(1)" $(HIDE_OUTPUT) &							\
	elif command -v ffplay $(HIDE_OUTPUT); then					\
		ffplay -nodisp -autoexit "$(1)" $(HIDE_OUTPUT) &		\
	fi;															\
fi;																\
} || true
endef

define PLAY_SOUND_LOOP
@{																\
if [ "$(SOUND)" = "1" ] && [ -f "$(1)" ]; then					\
	while true; do												\
		if command -v paplay >/dev/null 2>&1; then				\
			paplay "$(1)" >/dev/null 2>&1;						\
		elif command -v aplay >/dev/null 2>&1; then				\
			aplay "$(1)" >/dev/null 2>&1;						\
		elif command -v ffplay >/dev/null 2>&1; then			\
			ffplay -nodisp -autoexit "$(1)" >/dev/null 2>&1; 	\
		fi;														\
	done &														\
	echo $$! > /tmp/loop_sound.pid;								\
fi;																\
} || true
endef

define STOP_SOUND_LOOP
@{																\
if [ -f /tmp/loop_sound.pid ]; then								\
	kill `cat /tmp/loop_sound.pid` >/dev/null 2>&1 || true;		\
	rm -f /tmp/loop_sound.pid;									\
fi;																\
} || true
endef

#========================================================================#
#                            ANSI & TPUT CODES                           #
#========================================================================#

RED 			:=	"\\033[0;31m"
GREEN 			:=	"\\033[1;32m"
BLUE        	:=	"\\033[1;34m"
YELLOW 			:=	"\\033[1;33m"
MAGENTA			:=	"\\033[1;35m"
CYAN			:=	"\\033[0;36m"
WHITE			:=	"\\033[0;97m"
RESETCOLOR		:=	"\\033[0m"
CLEAR_SCREEN	:=	"\033[2J\033[H"
UP1   			:=	"\033[1A"
DOWN1			:=	"\033[1B"
CR    			:=	"\r"

FG_BLK			:=	\033[38;2;0;0;0m
FG_BLU			:=	\033[38;2;5;50;147m
FG_RED			:=	\033[38;2;226;0;1m
FG_YEL			:=	\033[38;2;255;246;7m
BG_BLK			:=	\033[48;2;0;0;0m
BG_BLU			:=	\033[48;2;5;50;147m
BG_RED			:=	\033[48;2;226;0;1m
BG_YEL			:=	\033[48;2;255;246;7m
A_RESET			:=	\033[0m

STY_BOLD  		:=	$(shell tput bold)
CLR_BLK			:=	$(shell tput setaf 0)
CLR_RED			:=	$(shell tput setaf 1)
CLR_GRN			:=	$(shell tput setaf 2)
CLR_YEL			:=	$(shell tput setaf 3)
CLR_BLU			:=	$(shell tput setaf 4)
CLR_MAG			:=	$(shell tput setaf 5)
CLR_CYA			:=	$(shell tput setaf 6)
CLR_WHI			:=	$(shell tput setaf 7)
CLR_GRE			:=	$(shell tput setaf 8)
CLR_BRED 		:=	$(shell tput setaf 9)
CLR_BGRN		:=	$(shell tput setaf 10)
CLR_BYEL		:=	$(shell tput setaf 11)
CLR_BBLU		:=	$(shell tput setaf 12)
CLR_BMAG		:=	$(shell tput setaf 13)
CLR_BCYA		:=	$(shell tput setaf 14)
CLR_BWHI		:=	$(shell tput setaf 15)
CLR_RES 		:=	$(shell tput sgr0)
CLR_CLR			:=	$(shell tput el)
BELL 			:=	$(shell tput bel)

#========================================================================#
#                           TERMINAL PROGRESS UI                         #
#========================================================================#

define PROGRESS_LINE
done=$$(find $(1) -maxdepth 1 -name '*.o' 2>/dev/null | wc -l);		\
total=$(2);															\
if [ $$total -eq 0 ]; then total=1; fi;								\
pct=$$(( done * 100 / total ));										\
fill=$$(( done * $(BAR_WIDTH) / total ));							\
if [ $$pct -le 33 ]; then color="\033[1;31m";						\
elif [ $$pct -le 66 ]; then color="\033[1;33m";						\
else color="\033[1;32m"; fi;										\
printf "\r$$color[%3d%%] [" $$pct;									\
for i in $$(seq 1 $(BAR_WIDTH)); do									\
	if [ $$i -le $$fill ]; then printf "█"; else printf " "; fi;	\
done;																\
printf "] %d/%d \033[0m" $$done $$total
endef

#========================================================================#
#                            ASCII  BANNERS                              #
#========================================================================#

define BANNER_MIRC
	$(PRINT) '%b\n' ""
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)         $(A_RESET)$(FG_BLK)▄▄▄▄▄▄▄▄▄▄▄▄▄$(A_RESET)    $(A_RESET)$(FG_BLK)▄▄▄▄▄▄▄▄▄$(A_RESET)          $(A_RESET)$(FG_BLK)▄▄▄▄▄▄▄▄▄▄$(A_RESET)                 $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)▄█$(A_RESET)$(FG_BLK)$(BG_BLU)▀▀▀▀▀▀▀▀▀▀▀▀▀$(A_RESET)$(FG_BLK)█▄██$(A_RESET)$(FG_BLK)$(BG_BLU)▀▀▀▀▀▀▀▀▀$(A_RESET)$(FG_BLK)██▄$(A_RESET)    $(A_RESET)$(FG_BLK)▄██$(A_RESET)$(FG_BLK)$(BG_BLU)▀▀▀▀▀▀▀▀▀▀$(A_RESET)$(FG_BLK)██▄$(A_RESET)              $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)█$(A_RESET)$(FG_BLK)$(BG_BLU)▀$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)$(BG_BLU)▀$(A_RESET)$(FG_BLK)█▄▄█$(A_RESET)$(FG_BLK)$(BG_BLU)▀$(A_RESET)$(FG_BLU)██████████████$(A_RESET)$(FG_BLK)$(BG_BLU)▀$(A_RESET)$(FG_BLK)█▄$(A_RESET)            $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)██████████████████████████████$(A_RESET)$(FG_BLK)$(BG_BLU)▀$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)           $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)████████████████████████████████$(A_RESET)$(FG_BLK)$(BG_BLU)▀$(A_RESET)$(FG_BLU)██████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)          $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)████████████████████████████████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)████████████████████████████████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)████████████████████████████████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██████$(A_RESET)$(FG_BLU)$(BG_BLK)▀$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)█████$(A_RESET)$(FG_BLU)$(BG_BLK)▀$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)   $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)   $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)   $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)   $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)   $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)       $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)   $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLU)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)    $(A_RESET)$(FG_BLK)▄▄▄██$(A_RESET)$(FG_BLU)███████████$(A_RESET)$(FG_BLU)$(BG_BLK)▀▀$(A_RESET)$(FG_BLK)██▄▄▄██$(A_RESET)$(FG_BLU)$(BG_BLK)▀$(A_RESET)$(FG_BLU)████████████$(A_RESET)$(FG_BLK)██▄$(A_RESET) $(A_RESET)$(FG_BLK)▀█$(A_RESET)$(FG_BLU)$(BG_BLK)▀▀$(A_RESET)$(FG_BLK)█████████$(A_RESET)$(FG_BLU)$(BG_BLK)▀▀$(A_RESET)$(FG_BLK)█▀$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)▄█$(A_RESET)$(FG_BLK)$(BG_RED)▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLK)$(BG_RED)▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_BLK)$(BG_YEL)▀▀$(A_RESET)$(FG_YEL)██████████$(A_RESET)$(FG_BLK)$(BG_YEL)▀▀▀$(A_RESET)$(FG_BLK)█▄$(A_RESET)        $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)████████████████$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)██▄$(A_RESET)     $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)█████████████$(A_RESET)$(FG_YEL)$(BG_BLK)▀▀$(A_RESET)$(FG_YEL)████$(A_RESET)$(FG_BLK)██$(A_RESET)    $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)█████████$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_YEL)██$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_YEL)████$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)█▄$(A_RESET)  $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)████████$(A_RESET)$(FG_BLK)███$(A_RESET)$(FG_YEL)██$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_YEL)████$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)█▄$(A_RESET) $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)█████████$(A_RESET)$(FG_BLK)███$(A_RESET)$(FG_YEL)██$(A_RESET)$(FG_BLK)$(BG_YEL)▀▀▀$(A_RESET)$(FG_YEL)████$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_BLK)█▀$(A_RESET) $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)▀█$(A_RESET)$(FG_RED)$(BG_BLK)▀▀▀▀▀▀▀▀▀▀▀▀▀▀▀$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)████████████████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)██████████$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)█$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_YEL)███████$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_BLK)█▀$(A_RESET)  $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_RED)$(BG_BLK)▀▀▀▀▀▀▀▀▀▀$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_YEL)██$(A_RESET)$(FG_BLK)█$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_YEL)██████████████$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_BLK)█▀$(A_RESET)    $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_BLK)███$(A_RESET)$(FG_BLK)$(BG_YEL)▀▀▀▀▀▀▀▀$(A_RESET)$(FG_YEL)███$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)███$(A_RESET)$(FG_YEL)$(BG_BLK)▀▀▀$(A_RESET)$(FG_YEL)█████$(A_RESET)$(FG_YEL)$(BG_BLK)▀▀▀$(A_RESET)$(FG_BLK)█▀$(A_RESET)      $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_BLK)███$(A_RESET)$(FG_YEL)████████████$(A_RESET)$(FG_BLK)██$(A_RESET) $(A_RESET)$(FG_BLK)▀▀▀█████▀▀▀$(A_RESET)        $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_BLK)███$(A_RESET)$(FG_YEL)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)                   $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_BLK)███$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_YEL)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)                  $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_BLK)████$(A_RESET)$(FG_YEL)██████████████$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)██▄▄▄▄$(A_RESET)            $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_BLK)██$(A_RESET) $(A_RESET)$(FG_BLK)▀█$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_YEL)███████████████$(A_RESET)$(FG_BLK)$(BG_YEL)▀▀▀▀$(A_RESET)$(FG_BLK)█████▄$(A_RESET)      $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_BLK)██$(A_RESET)  $(A_RESET)$(FG_BLK)▀█$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_YEL)███████████████████████$(A_RESET)$(FG_BLK)$(BG_YEL)▀$(A_RESET)$(FG_BLK)█▄$(A_RESET)    $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)██████████████$(A_RESET)$(FG_BLK)██$(A_RESET)    $(A_RESET)$(FG_BLK)▀█$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_YEL)████████████████████$(A_RESET)$(FG_YEL)$(BG_BLK)▀$(A_RESET)$(FG_BLK)█▀$(A_RESET)     $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)  $(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)███████████████$(A_RESET)$(FG_BLK)██$(A_RESET)$(FG_RED)$(BG_BLK)▀$(A_RESET)$(FG_RED)█████████████$(A_RESET)$(FG_BLK)██$(A_RESET)      $(A_RESET)$(FG_BLK)▀█$(A_RESET)$(FG_YEL)$(BG_BLK)▀▀$(A_RESET)$(FG_YEL)██████████████$(A_RESET)$(FG_YEL)$(BG_BLK)▀▀$(A_RESET)$(FG_BLK)█▀$(A_RESET)       $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)   $(A_RESET)$(FG_BLK)▀███████████████▀$(A_RESET) $(A_RESET)$(FG_BLK)▀█████████████▀$(A_RESET)         $(A_RESET)$(FG_BLK)▀▀██$(A_RESET)$(FG_YEL)$(BG_BLK)▀▀▀▀▀▀▀▀▀▀$(A_RESET)$(FG_BLK)██▀▀$(A_RESET)         $(A_RESET)"
	$(PRINT) '%b\n' "$(A_RESET)    $(A_RESET)                                                 $(A_RESET)$(FG_BLK)▀▀▀▀▀▀▀▀▀▀$(A_RESET)             $(A_RESET)"
	$(PRINT) '%b\n' ""
endef

#========================================================================#
#                            PRIMARY RULES                               #
#========================================================================#

all: $(DIR_OBJ) $(NAME)											## Build the project

$(DIR_OBJ):
	$(PRINT) $(CLEAR_SCREEN)
	$(ECHO)
	$(ECHO) $(YELLOW)Creating object directory...$(RESETCOLOR)
	$(MKDIR) $(DIR_OBJ)
	@> $(BUILD_LOG)
	$(ECHO)

$(NAME): $(OBJS)
	$(PRINT) '\n'
	@if [ -f "$(BUILD_LOG)" ]; then cat "$(BUILD_LOG)"; fi
	$(ECHO)
	$(ECHO) $(MAGENTA)Linking object files to create executable $(NAME)...$(RESETCOLOR)
	@$(LINK) $(OBJS) -o $@
	@$(call BANNER_MIRC)
	$(ECHO) $(GREEN)[✓] $(NAME) has been successfully built and up-to-date. ☺$(RESETCOLOR)
	$(ECHO)
	@$(call PLAY_SOUND,$(SND_DONE))

$(DIR_OBJ)/%.o: $(DIR_SRC)/%.cpp | $(DIR_OBJ)
	@$(MKDIR) $(dir $@)
	@$(COMPILE) $(CXXFLAGS) $< -o $@
	@$(call PROGRESS_LINE,$(DIR_OBJ),$(TOTAL_FILES))
	$(PRINT) '%b[✓]%b %bCompiled %s%b\n' "$(CLR_GRN)" "$(CLR_RES)" "$(CLR_CYA)" "$(notdir $<)" "$(CLR_RES)" >> "$(BUILD_LOG)"

#========================================================================#
#                              BONUS RULES                               #
#========================================================================#

bonus: all														## Build the project and the IRC bot
	@$(SUBMAKE) bot

bot: $(NAME_BONUS)												## Build only the IRC bot

$(DIR_BONUS_OBJ):
	$(ECHO) $(YELLOW)Creating bonus object directory...$(RESETCOLOR)
	$(MKDIR) $(DIR_BONUS_OBJ)
	@> $(BUILD_LOG_BONUS)

$(NAME_BONUS): $(OBJS_BONUS)
	$(PRINT) '\n'
	@if [ -f "$(BUILD_LOG_BONUS)" ]; then cat "$(BUILD_LOG_BONUS)"; fi
	$(ECHO)
	$(ECHO) $(MAGENTA)Linking object files to create executable $(NAME_BONUS)...$(RESETCOLOR)
	@$(LINK) $(OBJS_BONUS) -o $@
	@$(call BANNER_MIRC)
	$(ECHO) $(GREEN)[✓] $(NAME_BONUS) has been successfully built and up-to-date. ☺$(RESETCOLOR)
	$(ECHO)
	@$(call PLAY_SOUND,$(SND_DONE))

$(DIR_BONUS_OBJ)/%.o: $(DIR_SRC)/%.cpp | $(DIR_BONUS_OBJ)
	@$(COMPILE) $(CXXFLAGS) $(if $(filter rak00_main.cpp,$(notdir $<)),-DFT_IRC_BOT) $< -o $@
	@$(call PROGRESS_LINE,$(DIR_BONUS_OBJ),$(TOTAL_BONUS_FILES))
	$(PRINT) '%b[✓]%b %bCompiled %s%b\n' "$(CLR_GRN)" "$(CLR_RES)" "$(CLR_CYA)" "$(notdir $<)" "$(CLR_RES)" >> "$(BUILD_LOG_BONUS)"

run_bot: bot													## Run the bot (HOST, PORT, PASSWORD, BOT_NICK, BOT_CHANNEL)
	@$(call PLAY_SOUND,$(SND_RUNSTART))
	@./$(NAME_BONUS) "$(HOST)" "$(PORT)" "$(PASSWORD)" "$(BOT_NICK)" "$(BOT_CHANNEL)"

re_bonus: fclean												## Clean everything and rebuild the project and bonus
	@$(SUBMAKE) bonus

#========================================================================#
#                             UTILITY RULES                              #
#========================================================================#

clean:															## Clean up all object files
	$(ECHO)
	$(ECHO) $(RED)Cleaning up object files...$(RESETCOLOR)
	$(ECHO)
	$(RM) $(DIR_OBJ) $(DIR_BONUS_OBJ)

fclean: clean													## Clean up all object files and the executable(s)
	$(ECHO) $(RED)Cleaning up the executable...$(RESETCOLOR)
	$(ECHO)
	$(RM) $(NAME) $(NAME_BONUS)

re: fclean														## Clean everything and rebuild the project
	@$(SUBMAKE) all

turbo:															## Parallel build using all available CPU threads
	$(MAKE) --no-print-directory -j$(THREADS) all

run:															## Run the executable (PORT=6667 PASSWORD=password)
	@$(call PLAY_SOUND,$(SND_RUNSTART))
	@$(SUBMAKE)
	$(ECHO)
	@bash -lc 'exec ./$(NAME) "$$@"' -- "$(PORT)" "$(PASSWORD)"
	$(ECHO)

debug:															## Open debug mode selection menu
	$(ECHO) $(YELLOW)"\n╔════════════════════╗"
	$(ECHO) "║ Select debug mode: ║"
	$(ECHO) "║                    ║"
	$(ECHO) "║ 1) "$(RESETCOLOR)$(WHITE)"GDB"$(RESETCOLOR)$(YELLOW)"             ║"
	$(ECHO) "║ 2) "$(RESETCOLOR)$(WHITE)"Valgrind"$(RESETCOLOR)$(YELLOW)"        ║"
	$(ECHO) "╚════════════════════╝\n"$(RESETCOLOR)
	$(READ) "Enter choice [1-2]: " choice;									\
	case "$$choice" in														\
		1 | gdb)															\
			$(SUBMAKE) debug_gdb;;											\
		2 | valgrind | val)													\
			$(SUBMAKE) debug_valgrind_select;;								\
		*)																	\
			echo "$(CLR_RED)\nERROR: Invalid choice.$(CLR_RES)"; exit 1;;	\
	esac

debug_gdb:
	@$(SUBMAKE) re CXXFLAGS="$(CXXFLAGS) $(DEBUG_FLAGS)"
	gdb --args ./$(NAME) "$(PORT)" "$(PASSWORD)"

debug_valgrind_select:
	$(ECHO) $(YELLOW)"\n╔═══════════════════════╗"
	$(ECHO) "║ Select Valgrind mode: ║"
	$(ECHO) "║                       ║"
	$(ECHO) "║ 1) "$(RESETCOLOR)$(WHITE)"Normal"$(RESETCOLOR)$(YELLOW)"             ║"
	$(ECHO) "║ 2) "$(RESETCOLOR)$(WHITE)"Advanced"$(RESETCOLOR)$(YELLOW)"           ║"
	$(ECHO) "╚═══════════════════════╝\n"$(RESETCOLOR)
	$(READ) "Enter choice [1-2]: " vchoice;									\
	if [ "$$vchoice" = "1" ]; then											\
		$(SUBMAKE) --no-print-directory -s debug_valgrind NORMAL=1;			\
	elif [ "$$vchoice" = "2" ]; then										\
		$(SUBMAKE) --no-print-directory -s debug_valgrind ADVANCED=1;		\
	else																	\
		echo "$(CLR_RED)\nERROR: Invalid choice.$(CLR_RES)"; exit 1;		\
	fi

debug_valgrind:
ifeq ($(NORMAL),1)
	@$(SUBMAKE) re CXXFLAGS="$(CXXFLAGS) $(DEBUG_FLAGS)"
	@bash -lc 'exec valgrind ./$(NAME) "$$@"' -- "$(PORT)" "$(PASSWORD)"
	@$(call PLAY_SOUND,$(SND_VALEND))
endif
ifeq ($(ADVANCED),1)
	@$(SUBMAKE) re CXXFLAGS="$(CXXFLAGS) $(DEBUG_FLAGS)"
	@bash -lc 'exec valgrind $(VALGRIND_FLAGS) ./$(NAME) "$$@"' -- "$(PORT)" "$(PASSWORD)"
	@$(call PLAY_SOUND,$(SND_VALEND))
endif

play-sound:
	@if [ "$(SOUND)" = "1" ] && [ -f "$(START_SOUND)" ]; then			\
		if command -v paplay >/dev/null 2>&1; then						\
			paplay "$(START_SOUND)" >/dev/null 2>&1 &					\
		elif command -v aplay >/dev/null 2>&1; then						\
			aplay "$(START_SOUND)" >/dev/null 2>&1 &					\
		elif command -v ffplay >/dev/null 2>&1; then					\
			ffplay -nodisp -autoexit "$(START_SOUND)" >/dev/null 2>&1 &	\
		fi;																\
	fi

help:															## Display this help menu
	@awk 																										\
	'	BEGIN {																									\
			FS = ":.*##";																						\
			printf "$(CLR_BYEL)\nHELP MENU$(CLR_RES)\n => Usage:\n\tmake $(CLR_GRN)<target>$(CLR_RES)\n\n" }	\
		/^[a-zA-Z_0-9-]+:.*?##/			{ printf "\t$(CLR_GRN)%-15s$(CLR_RES) %s\n", $$1, $$2 }					\
		END {printf "\n"}																						\
	'	Makefile
	@$(call PLAY_SOUND,$(SND_HELP))

-include $(DEPS) $(DEPS_BONUS)

.PHONY: all clean fclean re turbo help play-sound run				\
		debug debug_gdb	debug_valgrind_select debug_valgrind		\
		bonus bot run_bot re_bonus debug_bot_gdb debug_bot_valgrind

.SILENT: clean fclean turbo
