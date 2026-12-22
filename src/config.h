#pragma once

// Persistent config lives at /data/GoldHEN/plugins/rdr2_custom_config.ini
#ifndef CONFIG_PATH
#define CONFIG_PATH "/data/GoldHEN/plugins/rdr2_custom_config.ini"
#endif

void config_load(void);    // no-op when the file does not exist
void config_save(void);    // writes every FeatureState field
void config_delete(void);  // removes the file
