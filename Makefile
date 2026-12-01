NAME := ircserv
CXX := c++
CXXFLAGS = -Wall -Wextra -Werror -std=c++98 -pedantic-errors

SRCS := main.cpp \
		Server_pollout.cpp \
		Client.cpp \
		Message.cpp \
		
OBJS = $(SRCS:.cpp=.o)

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(OBJS) -o $(NAME)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	$(RM) $(OBJS)

fclean: clean
	$(RM) $(NAME)

re:
	$(MAKE) fclean
	$(MAKE) all

.PHONY: all clean fclean re
