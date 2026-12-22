NAME		= doom-nukem
EDITOR		= doom-nukem-editor
DEMO_TOOL	= tools/mkdemo
DEMO_LEVEL	= map/demo.dnk

CC			= cc
CFLAGS		= -Wall -Wextra -Werror -std=gnu17 -O2

UNAME_S := $(shell uname -s)
ifeq ($(UNAME_S),Linux)
MINI_PATH	= minilibx-linux
MINIFLAGS	= -L $(MINI_PATH) -lmlx -lXext -lX11 -lm -lz
else
MINI_PATH	= minilibx
MINIFLAGS	= -L $(MINI_PATH) -lmlx -framework OpenGL -framework AppKit
endif
MLX			= $(MINI_PATH)/libmlx.a

INC			= -I inc -I common -I $(MINI_PATH)
HEADERS		= inc/doom.h common/level.h
ED_INC		= -I editor/inc -I common -I $(MINI_PATH)
ED_HEADERS	= editor/inc/editor.h common/level.h

COMMON_SRC	= common/level_io.c common/level_geom.c common/xpm_read.c \
			  common/catalog.c common/base64.c
GAME_SRC	= src/main.c src/render.c src/player.c src/input.c src/texture.c \
			  src/sprites.c src/objects.c src/hud.c src/world.c \
			  src/game.c src/audio.c src/combat.c src/ai.c src/trace.c \
			  src/menu.c
ED_SRC		= editor/src/main.c editor/src/draw.c editor/src/view.c \
			  editor/src/edit.c editor/src/panel.c editor/src/input.c \
			  editor/src/textures.c editor/src/things.c \
			  editor/src/triggers.c

OBJDIR		= obj
COMMON_OBJ	= $(COMMON_SRC:%.c=$(OBJDIR)/%.o)
GAME_OBJ	= $(GAME_SRC:%.c=$(OBJDIR)/%.o)
ED_OBJ		= $(ED_SRC:%.c=$(OBJDIR)/%.o)

all: $(NAME) $(EDITOR)

$(NAME): $(GAME_OBJ) $(COMMON_OBJ) $(MLX)
	$(CC) -o $@ $(GAME_OBJ) $(COMMON_OBJ) $(MINIFLAGS)

$(EDITOR): $(ED_OBJ) $(COMMON_OBJ) $(MLX)
	$(CC) -o $@ $(ED_OBJ) $(COMMON_OBJ) $(MINIFLAGS)

$(OBJDIR)/editor/%.o: editor/%.c $(ED_HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(ED_INC) -c $< -o $@

$(OBJDIR)/%.o: %.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(INC) -c $< -o $@

$(MLX):
	@make -C $(MINI_PATH)

$(DEMO_TOOL): tools/mkdemo.c $(COMMON_OBJ) common/level.h
	$(CC) $(CFLAGS) -I common -o $@ tools/mkdemo.c $(COMMON_OBJ) -lm

demo: $(DEMO_TOOL)
	./$(DEMO_TOOL) $(DEMO_LEVEL)

clean:
	@make -C $(MINI_PATH) clean
	rm -rf $(OBJDIR)

fclean: clean
	rm -f $(NAME) $(EDITOR) $(DEMO_TOOL)

re: fclean all

.PHONY: all demo clean fclean re
