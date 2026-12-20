include sources.mk
OUT ?= out
OBJ := $(FILES:%.c=$(OUT)/%.o)
FLAGS = -O2 -DNDEBUG -ffunction-sections -fdata-sections -std=gnu11 -fstack-usage -fno-strict-aliasing -Wno-incompatible-pointer-types -Ilibyuv/include -Iaom -Iwebp -Iavif/include -DAVIF_CODEC_AOM=1 -DAVIF_CODEC_AOM_DECODE=1
$(OUT)/libcovers.a: $(OBJ)
	$(AR) rcs $@ $^
$(OUT)/%.o: %.c Makefile sources.mk
	@mkdir -p $(dir $@)
	@$(CC) $(FLAGS) $(EXTRA) -MMD -MP -c $< -o $@
-include $(OBJ:.o=.d)
