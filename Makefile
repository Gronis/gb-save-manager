
###############################################################################
# Exit if unable to build
# GB_SAVE_MANAGER_BUILD_ENV is set inside the build container (docker/Dockerfile)
ifeq ($(strip $(GB_SAVE_MANAGER_BUILD_ENV)),)
ifeq ($(shell which docker),)
$(error "Error: Neither the build container or docker is found. Unable to build.")
endif
endif
###############################################################################

# Project Constants
OUTPUT			:= $(shell pwd)/build

# Build Targets
all: gb-companion_mb gb-companion_ram gb-save-manager gba-companion_mb gba-save-manager

clean:
	rm -r $(OUTPUT)


###############################################################################
# Build locally (inside docker container)
ifeq ($(shell which docker),)
###############################################################################

.PHONY: all clean gb-companion gb-companion_mb gb-companion_ram gb-save-manager gba-companion_mb gba-save-manager

gb-companion_ram:
	@(cd gb-companion && make OUTPUT=${OUTPUT} PROJECTNAME=gb-companion_ram CODE_LOC=0xC000 STACK_PTR=0xDFF0)

gb-companion:
	@(cd gb-companion && make OUTPUT=${OUTPUT})

gb-companion_mb:
	@(cd gba-switch2gbc && make VRAM_ROM=gb-companion.gbc WRAM_ROM=ram_code.gbc OUTPUT=${OUTPUT})

gb-save-manager:
	@(cd gb-save-manager && make OUTPUT=${OUTPUT})

gba-companion_mb:
	@(cd gba-companion && make OUTPUT=${OUTPUT})

gba-save-manager:
	@(cd gba-save-manager && make OUTPUT=${OUTPUT})

###############################################################################
# Build using docker (on host machine)
else
ifeq ($(strip $(GB_SAVE_MANAGER_BUILD_ENV)),)
###############################################################################

$(OUTPUT)/.:
	@mkdir -p $(OUTPUT)

$(OUTPUT)/.docker: $(OUTPUT)/. docker/* docker/*/* docker/*/*/*
	@(cd docker && docker build . -t gbdev)
	@touch $(OUTPUT)/.docker

gb-companion_ram:
	@(docker run --rm -it -v `pwd`:/workdir gbdev bash -c "cd /workdir && make gb-companion_ram")

%: %/* $(OUTPUT)/.docker %/Makefile
	@(docker run --rm -it -v `pwd`:/workdir gbdev bash -c "cd /workdir && make $@")

%_mb: $(OUTPUT)/.docker
	@(docker run --rm -it -v `pwd`:/workdir gbdev bash -c "cd /workdir && make $@")

endif
endif
