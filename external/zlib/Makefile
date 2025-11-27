SRC = adler32.c compress.c crc32.c deflate.c gzclose.c gzlib.c gzread.c gzwrite.c \
      infback.c inffast.c inflate.c inftrees.c trees.c uncompr.c zutil.c

OBJS := $(patsubst %.c,$(OBJ)/zlib/%.o,$(SRC))

all: $(LIB_OUT)/libz$(LIB_EXT)

$(SLIB)/libz.dll: $(LIB)/libz.a
	@echo -e "  LD\t    `basename $@`"
	@$(LD) -shared -o $(SLIB)/svbz.dll \
		-Wl,--export-all-symbols \
		-Wl,--enable-auto-import \
		-Wl,--whole-archive $^ \
		-Wl,--no-whole-archive $(DLL_RES)

$(LIB)/libz.a: $(OBJS)
	@$(MKDIR) -p `dirname $@`
	@echo -e "  AR\t    `basename $@`"
	@$(AR) $(ARFLAGS) $@ $^

$(OBJ)/zlib/%.o: %.c
	@$(MKDIR) -p `dirname $@`
	@echo -e "  CC\t    `basename $<`"
	@$(CC) $(CFLAGS) -c $< -o $@
