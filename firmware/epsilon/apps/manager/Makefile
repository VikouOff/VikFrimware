SOURCES_apps += $(addprefix $(PATH_apps)/manager/,$(addsuffix :-test, \
  app.cpp \
  controller.cpp \
))

$(call depends_on_transparent_themed_image,apps,$(PATH_apps)/manager/app.cpp,$(PATH_apps)/icons/light/manager_light_icon.png,$(PATH_apps)/icons/dark/manager_dark_icon.png,:-test)

$(call i18n_without_universal,manager/i18n/base)
