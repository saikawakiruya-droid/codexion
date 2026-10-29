NAME		= codexion

CC			= cc
CFLAGS		= -Wall -Wextra -Werror -pthread
INCLUDES	= -Iinclude

SRC_DIR		= src
OBJ_DIR		= obj
HEADER		= include/codexion.h include/structs.h

SRCS		= main.c \
			  setup/parse.c \
			  setup/init.c \
			  thread/run.c \
			  thread/event.c \
			  thread/coder.c \
			  thread/monitor.c \
			  util/time.c \
			  util/log.c \
			  util/log_format.c \
			  dongle/heap.c \
			  dongle/heap_operations.c \
			  dongle/dongle.c \
			  dongle/request.c \
			  dongle/acquire.c

OBJS		= $(addprefix $(OBJ_DIR)/, $(SRCS:.c=.o))

all: $(NAME)

$(NAME): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(NAME)

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c $(HEADER) Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
