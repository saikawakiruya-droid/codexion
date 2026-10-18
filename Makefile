NAME		= codexion
CC			= cc
CFLAGS		= -Wall -Wextra -Werror -pthread
INCLUDES	= -I.

SRCS		= main.c \
			  src/parse_args.c \
			  src/arg_error.c
OBJS		= $(SRCS:.c=.o)

TEST_BIN	= test/test_parse_args
TEST_SRCS	= test/test_parse_args.c \
			  src/parse_args.c \
			  src/arg_error.c

all: $(NAME)

$(NAME): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(NAME)

%.o: %.c codexion.h
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

# -DDEBUG build: prints arg_fail() diagnostics (docs/decisions.md 2026-09-05).
# Rebuilds from scratch so no object mixes debug/non-debug flags.
debug: fclean
	$(MAKE) CFLAGS="$(CFLAGS) -DDEBUG" $(NAME)

# Builds and runs the parse_args test program (test/, see test/README.md).
# Not part of the graded 42 submission; not norm-checked.
test: $(TEST_BIN)
	./$(TEST_BIN)

$(TEST_BIN): $(TEST_SRCS) codexion.h
	$(CC) $(CFLAGS) $(INCLUDES) $(TEST_SRCS) -o $(TEST_BIN)

clean:
	rm -f $(OBJS) $(TEST_BIN)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re debug test
