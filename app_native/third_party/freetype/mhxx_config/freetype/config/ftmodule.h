/*
 * MHXX (app_native/third_party/freetype): the modules FreeType is built with here, for the Japanese letters of the
 * phone's own fonts (ui.cpp): TrueType, CFF and CFF2 outlines (the variable Noto Sans CJK of newer Android systems),
 * the SFNT tables, the PostScript helpers the CFF driver needs, and the anti-aliased renderer. Used in place of
 * FreeType's own include/freetype/config/ftmodule.h (this folder comes first in the include path).
 */
FT_USE_MODULE( FT_Driver_ClassRec, tt_driver_class )
FT_USE_MODULE( FT_Driver_ClassRec, cff_driver_class )
FT_USE_MODULE( FT_Module_Class, psaux_module_class )
FT_USE_MODULE( FT_Module_Class, psnames_module_class )
FT_USE_MODULE( FT_Module_Class, pshinter_module_class )
FT_USE_MODULE( FT_Module_Class, sfnt_module_class )
FT_USE_MODULE( FT_Renderer_Class, ft_smooth_renderer_class )

/* EOF */
