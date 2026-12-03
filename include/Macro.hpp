/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   Macro.hpp                                          :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tgozpina <tgozpina@student.42istanbul.c    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/02/24 14:32:18 by tgozpina          #+#    #+#             */
/*   Updated: 2026/12/03 13:10:45 by tgozpina         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#ifndef MACRO_HPP
# define MACRO_HPP

// IRC Numeric Replies
# define RPL_WELCOME			"001"
# define ERR_NOSUCHCHANNEL		"403"
# define ERR_TOOMANYCHANNELS	"405"
# define ERR_NONICKNAMEGIVEN	"431"
# define ERR_ERRONEUSNICKNAME	"432"
# define ERR_NICKNAMEINUSE		"433"
# define ERR_NICKCOLLISION		"436"
# define ERR_ALREADYREGISTRED	"462"
# define ERR_PASSWDMISMATCH		"464"
# define ERR_YOUREBANNEDCREEP	"465"
# define ERR_CHANNELISFULL		"471"
# define ERR_INVITEONLYCHAN		"473"
# define ERR_BANNEDFROMCHAN		"474"
# define ERR_BADCHANNELKEY		"475"
# define ERR_BADCHANMASK		"476"

// ANSI Codes
# define BLACK					"\x1B[30m"
# define RED					"\x1B[31m"
# define GREEN					"\x1B[32m"
# define YELLOW					"\x1B[33m"
# define BLUE					"\x1B[34m"
# define MAGENTA				"\x1B[35m"
# define CYAN					"\x1B[36m"
# define WHITE					"\x1B[37m"
# define ORANGE					"\x1B[38;5;208m"
# define BOLD					"\x1B[1m"
# define RESET					"\x1B[0m"

// IRC Codes
# define IRC_RED				"\x03" "04"
# define IRC_LIGHT_GREEN		"\x03" "09"
# define IRC_ORANGE				"\x03" "07"
# define IRC_CYAN				"\x03" "11"
# define IRC_YELLOW				"\x03" "08"
# define IRC_BLUE				"\x03" "71"
# define IRC_MAGENTA			"\x03" "13"
# define IRC_LIGHT_PURPLE		"\x03" "85"
# define IRC_PURPLE				"\x03" "73"
# define IRC_DARK_PURPLE		"\x03" "49"
# define IRC_BOLD				"\x02"
# define IRC_RESET				"\x0F"

#endif
