/* assets.c: links the files of assets/ into the ELF. */
#include "assets.h"

#include <freak/embed.h>

FK_EMBED(asset_models, "assets/models.bin");
FK_EMBED(asset_stadium, "assets/stadium.bin");
FK_EMBED(asset_ui, "assets/ui.bin");
FK_EMBED(asset_sounds, "assets/sounds.bin");
FK_EMBED(asset_save_icon, "assets/save_icon.bin");
