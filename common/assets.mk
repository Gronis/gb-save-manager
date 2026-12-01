###############################################################################
# Rules for data built into the GB and GBA images, with the tools of the
# build container (docker/):
#
#   %.bin       PNG to 8x8 tiles, 1 bit per pixel (png2bin)
#   %_bin.h     a .bin as a C header (bin2c), named after the file
#   %_gbc.h     a GB image as a C header, to include it in another image.
#               makebin pads GB images with FFh bytes to a full size, which
#               is left out (-s), so the image that includes it stays small.
#
# Included by gb-common/gb.mk and gba-common/project.mk.
###############################################################################

%.bin: %.png
	png2bin $<

%_bin.h: %.bin
	bin2c $< $(notdir $(basename $<)) > $@

%_gbc.h: %.gbc
	bin2c -s $< $(notdir $(basename $<)) > $@

# Files made on the way (copied PNGs, .bin) are kept after the build, to look
# into what went into an image
.SECONDARY:
