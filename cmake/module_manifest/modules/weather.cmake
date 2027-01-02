# ---------------------------------------------------------------------------
# Host package: weather
# ---------------------------------------------------------------------------

# L6 -- weather
# Precipitation (Weather) only needs graphics. Interactive Snow applies to
# procgen heightmaps and is an OPTIONAL_DEPS bridge. Trimming procgen excludes
# the snow sources and drops the Snow script slot.
eve_declare_module(NAME weather LAYER 6 SCRIPT Weather Snow SLOT weather snow
                   DEPS graphics
                   OPTIONAL_DEPS procgen
                   GROUP 3d web)
