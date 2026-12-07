NAME		= codexion

CC			= cc
CFLAGS		= -Wall -Wextra -Werror -pthread
INCLUDES	= -Iinclude

OBJ_DIR		= obj
HEADERS		= include/codexion.h \
			  include/codexion_types.h \
			  include/internal.h

SRCS		= main.c \
			  src/setup/parse.c \
			  src/setup/init.c \
			  src/thread/run.c \
			  src/thread/event.c \
			  src/thread/coder.c \
			  src/thread/monitor.c \
			  src/util/time.c \
			  src/util/log.c \
			  src/util/log_format.c \
			  src/util/log_write.c \
			  src/dongle/heap.c \
			  src/dongle/heap_operations.c \
			  src/dongle/priority.c \
			  src/dongle/dongle.c \
			  src/dongle/request.c \
			  src/dongle/acquire.c

OBJS		= $(addprefix $(OBJ_DIR)/, $(SRCS:.c=.o))

all: $(NAME)

$(NAME): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(NAME)

$(OBJ_DIR)/%.o: %.c $(HEADERS) Makefile
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -rf $(OBJ_DIR)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re
