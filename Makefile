##
## EPITECH PROJECT, 2026
## G-NWP-400-LIL-4-1-myftp-56
## File description:
## Makefile
##

SRC 		=	src/main.cpp			\
				src/Server.cpp 			\
        		src/Client.cpp			\
        		src/CommandHandler.cpp	\
        		src/DataConnection.cpp	\
        		src/FileTransfer.cpp	\
        		src/Utils.cpp

OBJ 		=	$(SRC:.cpp=.o)

CXX 		=	g++

CXXFLAGS	=	-Wall -Wextra -Werror -std=c++20 -iquote include

RM 			=	rm -f

NAME 		=	myftp

all: $(NAME)

$(NAME): $(OBJ)
	$(CXX) $(CXXFLAGS) $(OBJ) -o $(NAME)

clean:
	$(RM) $(OBJ)

fclean: clean
	$(RM) $(NAME)

re: fclean all

.PHONY: all clean fclean re
