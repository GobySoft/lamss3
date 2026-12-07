DECKS := $(patsubst %/slides.md,%,$(wildcard */slides.md))

.PHONY: all pdf html clean $(DECKS)

all pdf html clean:
	@for deck in $(DECKS); do $(MAKE) -C $$deck $@ || exit 1; done

$(DECKS):
	$(MAKE) -C $@
