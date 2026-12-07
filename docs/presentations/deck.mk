# Included by each deck's Makefile.
PRESENTATIONS := $(abspath $(dir $(lastword $(MAKEFILE_LIST))))
MARP ?= npx -y @marp-team/marp-cli@4.5.1
MARP_FLAGS ?= --no-stdin --allow-local-files --html --browser-timeout 60 --theme-set $(PRESENTATIONS)/theme

SLIDES := slides.md
DEPS := $(SLIDES) $(wildcard figs/*) $(wildcard $(PRESENTATIONS)/theme/*)

.PHONY: all pdf html clean

all: pdf

pdf: slides.pdf

html: slides.html

slides.pdf: $(DEPS)
	$(MARP) $(MARP_FLAGS) --pdf -o $@ $<

slides.html: $(DEPS)
	$(MARP) $(MARP_FLAGS) -o $@ $<

clean:
	rm -f slides.pdf slides.html
