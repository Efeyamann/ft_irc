/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   BotCommander.cpp                                   :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tgozpina <tgozpina@student.42istanbul.c    +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/11/18 02:30:31 by tgozpina          #+#    #+#             */
/*   Updated: 2026/12/03 11:34:06 by tgozpina         ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "../include/Bot.hpp"
#include "../include/Macro.hpp"
#include <cctype>
#include <cstdlib>
#include <sstream>

static std::string	randomEntry(const char* const entries[], size_t count) {
	return entries[static_cast<size_t>(std::rand()) % count];
}

std::string	Bot::executeCommand_(const std::string& text, const std::string& sender) const {
	static const char* const kQuotes[] = {
		"You shall not pass!",
		"One does not simply walk into Mordor.",
		"My precious.",
		"I am no man!",
		"I'm going on an adventure!",
		"May the Force be with you.",
		"I find your lack of faith disturbing.",
		"No. I am your father.",
		"Do. Or do not. There is no try.",
		"It's a trap!",
		"There is no spoon.",
		"I know kung fu.",
		"What is real?",
		"I'm gonna make him an offer he can't refuse.",
		"Leave the gun. Take the cannoli.",
		"Keep your friends close, but your enemies closer.",
		"Zed's dead, baby. Zed's dead.",
		"Royale with cheese.",
		"As far back as I can remember, I always wanted to be a gangster.",
		"Say hello to my little friend!",
		"I'll be back.",
		"Hasta la vista, baby.",
		"Game over, man! Game over!",
		"I've seen things you people wouldn't believe.",
		"I'm sorry, Dave. I'm afraid I can't do that.",
		"Roads? Where we're going, we don't need roads.",
		"Great Scott!",
		"Life, uh, finds a way.",
		"E.T. phone home.",
		"Welcome to Earth!",
		"Yippee-ki-yay, motherfucker.",
		"It's not the years, honey. It's the mileage.",
		"He chose poorly.",
		"Yo, Adrian! I did it!",
		"I feel the need - the need for speed!",
		"Are you not entertained?",
		"They may take our lives, but they'll never take our freedom!",
		"This is Sparta!",
		"Why so serious?",
		"I'm Batman.",
		"Get busy living, or get busy dying.",
		"The first rule of Fight Club is: you do not talk about Fight Club.",
		"My mama always said life was like a box of chocolates.",
		"I'm tired, boss.",
		"In case I don't see ya, good afternoon, good evening, and good night!",
		"Carpe diem. Seize the day, boys.",
		"It's not your fault.",
		"You can't handle the truth!",
		"I'm the king of the world!",
		"Wilson!",
		"Here's looking at you, kid.",
		"We'll always have Paris.",
		"Frankly, my dear, I don't give a damn.",
		"There's no place like home.",
		"Rosebud.",
		"All right, Mr. DeMille, I'm ready for my close-up.",
		"We all go a little mad sometimes.",
		"You're gonna need a bigger boat.",
		"You talkin' to me?",
		"I love the smell of napalm in the morning.",
		"What's in the box?",
		"I see dead people.",
		"They call me Mr. Tibbs!",
		"The greatest trick the Devil ever pulled was convincing the world he didn't exist.",
		"I'm having an old friend for dinner.",
		"What we've got here is failure to communicate.",
		"Forget it, Jake. It's Chinatown.",
		"Gentlemen, you can't fight in here! This is the War Room!",
		"I'm walking here! I'm walking here!",
		"Attica! Attica!",
		"Well, nobody's perfect.",
		"I am serious. And don't call me Shirley.",
		"We came, we saw, we kicked its ass!",
		"Yeah, well, you know, that's just, like, your opinion, man.",
		"It's just a flesh wound.",
		"Inconceivable!",
		"Don't drive angry.",
		"Yeah, baby!",
		"What is this? A center for ants?",
		"On Wednesdays we wear pink.",
		"You mustn't be afraid to dream a little bigger, darling.",
		"Mankind was born on Earth. It was never meant to die here.",
		"You either die a hero or you live long enough to see yourself become the villain.",
		"I am Iron Man.",
		"I can do this all day.",
		"Avengers, assemble.",
		"Wakanda forever!",
		"With great power comes great responsibility.",
		"Witness me!",
		"I'm going to have to science the shit out of this.",
		"To infinity and beyond!",
		"Just keep swimming.",
		"Hakuna Matata!",
		"Ogres are like onions.",
		"Ohana means family.",
		"Adventure is out there!",
		"You're a wizard, Harry.",
		"It does not do to dwell on dreams and forget to live.",
		"Always.",
		"Why is the rum gone?",
		"Stick around!",
		"What the hell are you?",
		"If it bleeds, we can kill it.",
		"I'm gonna have me some fun!",
		"It's over Johnny.",
		"Anytime...",
		"I am the law!",
		"I ain't got time to bleed!",
		"You're one ugly motherfucker!",
		"You have been terminated.",
		"I'm an obsolete design.",
		"It is time."
	};
	static const char* const kAnswers[] = {
		IRC_LIGHT_PURPLE "It is certain.",
		IRC_LIGHT_PURPLE "It is decidedly so.",
		IRC_LIGHT_PURPLE "Without a doubt.",
		IRC_LIGHT_PURPLE "Yes, definitely.",
		IRC_LIGHT_PURPLE "You may rely on it.",
		IRC_LIGHT_PURPLE "As I see it, yes.",
		IRC_LIGHT_PURPLE "Most likely.",
		IRC_LIGHT_PURPLE "Outlook good.",
		IRC_LIGHT_PURPLE "Yes.",
		IRC_LIGHT_PURPLE "Signs point to yes.",
		IRC_PURPLE "Reply hazy, try again.",
		IRC_PURPLE "Ask again later.",
		IRC_PURPLE "Better not tell you now.",
		IRC_PURPLE "Cannot predict now.",
		IRC_PURPLE "Concentrate and ask again.",
		IRC_DARK_PURPLE "Don't count on it.",
		IRC_DARK_PURPLE "My reply is no.",
		IRC_DARK_PURPLE "My sources say no.",
		IRC_DARK_PURPLE "Outlook not so good.",
		IRC_DARK_PURPLE "Very doubtful."
	};
	static const char* const kAsl[] = {
		"42/Bot/127.0.0.1",
		"98/C++/localhost",
		"Ageless/Genderless/Somewhere in RAM",
		"Single, available, and listening on port 6667.",
		"Born in 1998, written in C++, living on localhost.",
		"42/Bot/127.0.0.1",
	};

	std::istringstream input(text);
	std::string command;
	input >> command;
	command = toLower_(command);

	if (command == "!help")
		return IRC_BOLD IRC_YELLOW "Commands: !ask, !asl, !coin, !dice, !hello, !help, !ping, !quote, !slap, !time, !whoami" IRC_RESET;
	if (command == "!ping")
		return IRC_BOLD "Pong!" IRC_RESET;
	if (command == "!hello" || command == "!hi")
		return IRC_BOLD "Hello, " + sender + "!" IRC_RESET;
	if (command == "!asl")
    	return IRC_BOLD IRC_MAGENTA + randomEntry(kAsl, sizeof(kAsl) / sizeof(kAsl[0])) + IRC_RESET;
	if (command == "!whoami")
		return IRC_BOLD "You are " IRC_ORANGE + sender + IRC_RESET IRC_BOLD "." IRC_RESET;
	if (command == "!dice") {
		std::ostringstream result;
		result << IRC_BOLD IRC_CYAN "You rolled a " << (std::rand() % 6 + 1) << "." IRC_RESET;
		return result.str();
	}
	if (command == "!coin")
		return std::rand() % 2 == 0 ? IRC_BOLD IRC_CYAN "Heads!" IRC_RESET : IRC_BOLD IRC_CYAN "Tails!" IRC_RESET;
	if (command == "!quote")
		return IRC_BOLD IRC_BLUE + randomEntry(kQuotes, sizeof(kQuotes) / sizeof(kQuotes[0])) + IRC_RESET;
	if (command == "!ask") {
		std::string question;
		if (!(input >> question))
			return IRC_BOLD IRC_RED "Usage: !ask <question>" IRC_RESET;
		return IRC_BOLD + randomEntry(kAnswers, sizeof(kAnswers) / sizeof(kAnswers[0])) + IRC_RESET;
	}
	if (command == "!time") {
		std::time_t now = std::time(NULL);
		std::tm* local_time = std::localtime(&now);
		char time_buffer[64];
		if (!local_time || !std::strftime(time_buffer, sizeof(time_buffer), "%d.%m.%Y - %H:%M:%S", local_time))
			return IRC_BOLD IRC_RED "Local time is unavailable." IRC_RESET;
		return std::string(IRC_BOLD IRC_ORANGE "Local time: ") + time_buffer + IRC_RESET;
	}
	if (command == "!slap") {
		std::string target;

		if (!(input >> target))
			return IRC_BOLD IRC_RED "Usage: !slap <nickname>" IRC_RESET;
		if (!isValidToken_(target))
			return IRC_BOLD IRC_RED "Invalid nickname." IRC_RESET;
		return "\x01" "ACTION " IRC_BOLD "slaps " + target + " around a bit with a large trout." IRC_RESET "\x01";
	}
	return IRC_BOLD IRC_RED "Unknown command. Type !help." IRC_RESET;
}
