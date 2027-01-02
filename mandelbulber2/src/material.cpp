/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
 *                                        ,=mm=§M ]=4 yJKA"/-Nsaj  "Bw,==,,
 * This file is part of Mandelbulber.    §R.r= jw",M  Km .mM  FW ",§=ß., ,TN
 *                                     ,4R =%["w[N=7]J '"5=],""]]M,w,-; T=]M
 * Mandelbulber is free software:     §R.ß~-Q/M=,=5"v"]=Qf,'§"M= =,M.§ Rz]M"Kw
 * you can redistribute it and/or     §w "xDY.J ' -"m=====WeC=\ ""%""y=%"]"" §
 * modify it under the terms of the    "§M=M =D=4"N #"%==A%p M§ M6  R' #"=~.4M
 * GNU General Public License as        §W =, ][T"]C  §  § '§ e===~ U  !§[Z ]N
 * published by the                    4M",,Jm=,"=e~  §  §  j]]""N  BmM"py=ßM
 * Free Software Foundation,          ]§ T,M=& 'YmMMpM9MMM%=w=,,=MT]M m§;'§,
 * either version 3 of the License,    TWw [.j"5=~N[=§%=%W,T ]R,"=="Y[LFT ]N
 * or (at your option)                   TW=,-#"%=;[  =Q:["V""  ],,M.m == ]N
 * any later version.                      J§"mr"] ,=,," =="""J]= M"M"]==ß"
 *                                          §= "=C=4 §"eM "=B:m|4"]#F,§~
 * Mandelbulber is distributed in            "9w=,,]w em%wJ '"~" ,=,,ß"
 * the hope that it will be useful,                 . "K=  ,=RMMMßM"""
 * but WITHOUT ANY WARRANTY;                            .'''
 * without even the implied warranty
 * of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * See the GNU General Public License for more details.
 * You should have received a copy of the GNU General Public License
 * along with Mandelbulber. If not, see <http://www.gnu.org/licenses/>.
 *
 * ###########################################################################
 *
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * cMaterial class - container class to hold all information about a material
 */

#include "material.h"

#include "files.h"
#include "initparameters.hpp"
#include "netrender.hpp"
#include "parameters.hpp"
#include "texture_enums.hpp"

cMaterial::cMaterial()
{
	id = -1;
	shading = 0.0;
	specular = 0.0;
	specularWidth = 0.0;
	specularPlasticEnable = false;
	specularMetallic = 0.0;
	specularMetallicRoughness = 0.0;
	specularMetallicWidth = 0.0;
	reflectance = 0.0;
	luminosity = 0.0;
	luminosityEmissive = 0.0;
	surfaceRoughness = 0.0;
	coloring_speed = 0.0;
	paletteOffset = 0.0;
	fresnelReflectance = 0.0;
	transparencyIndexOfRefraction = 0.0;
	transparencyOfInterior = 0.0;
	transparencyOfSurface = 0.0;
	useColorsFromPalette = false;
	useColorTexture = false;
	useDiffusionTexture = false;
	useLuminosityTexture = false;
	luminosityTextureMultiply = false;
	useDisplacementTexture = false;
	useNormalMapTexture = false;
	useReflectanceTexture = false;
	useTransparencyTexture = false;
	useTransparencyAlphaTexture = false;
	useRoughnessTexture = false;
	iridescenceEnabled = false;
	textureMappingType = texture::mappingPlanar;
	colorTextureIntensity = 0.0;
	diffusionTextureIntensity = 0.0;
	luminosityTextureIntensity = 0.0;
	reflectanceTextureIntensity = 0.0;
	transparencyTextureIntensity = 0.0;
	transparencyTextureIntensityVol = 0.0;
	transparencyAlphaTextureIntensity = 0.0;
	transparencyAlphaTextureIntensityVol = 0.0;
	roughnessTextureIntensity = 0.0;
	displacementTextureHeight = 0.0;
	normalMapTextureFromBumpmap = false;
	normalMapTextureInvertGreen = false;
	normalMapTextureHeight = 0.0;
	metallic = false;
	iridescenceEnabled = false;
	iridescenceIntensity = 0.0;
	iridescenceSubsurfaceThickness = 0.0;
	textureFractalizeStartIteration = 0;
	textureFractalize = false;
	textureFractalizeCubeSize = 0.0;
	roughSurface = false;
	insideColoringEnable = false;
	subsurfaceScattering = false;
	surfaceGradientEnable = false;
	specularGradientEnable = false;
	diffuseGradientEnable = false;
	luminosityGradientEnable = false;
	roughnessGradientEnable = false;
	reflectanceGradientEnable = false;
	transparencyGradientEnable = false;
	perlinNoiseEnable = false;
	perlinNoiseIterations = 0;
	perlinNoiseValueOffset = 0.0f;
	perlinNoiseColorIntensity = 0.0f;
	perlinNoiseLuminosityIntensity = 0.0f;
	perlinNoiseDisplacementIntensity = 0.0f;
	perlinNoiseReflectanceIntensity = 0.0f;
	perlinNoiseTransparencyColorIntensity = 0.0f;
	perlinNoiseTransparencyAlphaIntensity = 0.0f;
	perlinNoiseTransparencyColorIntensityVol = 0.0f;
	perlinNoiseTransparencyAlphaIntensityVol = 0.0f;
	perlinNoiseAbs = false;
	perlinNoiseColorEnable = false;
	perlinNoiseColorInvert = false;
	perlinNoiseLuminosityEnable = false;
	perlinNoiseLuminosityInvert = false;
	perlinNoiseDisplacementEnable = false;
	perlinNoiseDisplacementInvert = false;
	perlinNoiseReflectanceEnable = false;
	perlinNoiseReflectanceInvert = false;
	perlinNoiseTransparencyColorEnable = false;
	perlinNoiseTransparencyColorInvert = false;
	perlinNoiseTransparencyAlphaEnable = false;
	perlinNoiseTransparencyAlphaInvert = false;
}

cMaterial::cMaterial(int _id, const std::shared_ptr<cParameterContainer> materialParam,
	bool loadTextures, bool quiet, bool useNetRender)
{
	setParameters(_id, materialParam, loadTextures, quiet, useNetRender);
}

// cMaterial::~cMaterial() = default;

// this static list will be use to optimize usage of material parameters
QStringList cMaterial::paramsList = {
	"color_texture_intensity",
	"coloring_palette_offset",
	"coloring_palette_size",
	"coloring_random_seed",
	"coloring_speed",
	"diffusion_texture_intensity",
	"displacement_texture_height",
	"fake_lights_color",
	"fake_lights_color_2",
	"fake_lights_color_2_enabled",
	"fake_lights_color_3",
	"fake_lights_color_3_enabled",
	"fake_lights_enabled",
	"fake_lights_intensity",
	"fake_lights_max_iter",
	"fake_lights_min_iter",
	"fake_lights_orbit_rotation",
	"fake_lights_orbit_trap",
	"fake_lights_orbit_trap_line_length",
	"fake_lights_orbit_trap_shape",
	"fake_lights_orbit_trap_size",
	"fake_lights_relative_center",
	"fake_lights_thickness",
	"file_color_texture",
	"file_diffusion_texture",
	"file_displacement_texture",
	"file_luminosity_texture",
	"file_normal_map_texture",
	"file_reflectance_texture",
	"file_transparency_texture",
	"file_transparency_alpha_texture",
	"file_roughness_texture",
	"fractal_coloring_add_enabled_false",
	"fractal_coloring_add_max",
	"fractal_coloring_add_spread",
	"fractal_coloring_add_start_value",
	"fractal_coloring_algorithm",
	"fractal_coloring_aux_color_false",
	"fractal_coloring_aux_color_hybrid_weight",
	"fractal_coloring_aux_color_scale1",
	"fractal_coloring_aux_color_weight",
	"fractal_coloring_color_4D_enabled_false",
	"fractal_coloring_color_preV215_false",
	"fractal_coloring_cos_add",
	"fractal_coloring_cos_enabled_false",
	"fractal_coloring_cos_period",
	"fractal_coloring_cos_start_value",
	"fractal_coloring_extra_color_enabled_false",
	"fractal_coloring_extra_color_options_false",
	"fractal_coloring_global_palette_false",
	"fractal_coloring_i_start_value",
	"fractal_coloring_ic_fabs_enabled_false",
	"fractal_coloring_ic_rad_enabled_false",
	"fractal_coloring_ic_rad_weight",
	"fractal_coloring_ic_xyz_enabled_false",
	"fractal_coloring_init_cond_enabled_false",
	"fractal_coloring_initial_color_value",
	"fractal_coloring_iter_add_scale_enabled_true",
	"fractal_coloring_iter_add_scale",
	"fractal_coloring_iter_group_enabled_false",
	"fractal_coloring_iter_scale_enabled_false",
	"fractal_coloring_iter_scale",
	"fractal_coloring_line_direction",
	"fractal_coloring_max_color_value",
	"fractal_coloring_min_color_value",
	"fractal_coloring_orbit_trap_scale1",
	"fractal_coloring_orbit_trap_true",
	"fractal_coloring_orbit_trap_weight",
	"fractal_coloring_parab_enabled_false",
	"fractal_coloring_parab_scale",
	"fractal_coloring_parab_start_value",
	"fractal_coloring_rad_div_1e13_false",
	"fractal_coloring_rad_div_de_1e13_false",
	"fractal_coloring_rad_div_de_enabled_false",
	"fractal_coloring_rad_div_de_squared_false",
	"fractal_coloring_rad_div_de_scale1",
	"fractal_coloring_rad_div_de_weight",
	"fractal_coloring_rad_enabled_false",
	"fractal_coloring_rad_squared_enabled_false",
	"fractal_coloring_rad_weight",
	"fractal_coloring_round_enabled_false",
	"fractal_coloring_round_scale",
	"fractal_coloring_sphere_radius",
	"fractal_coloring_temp_limit_false", // TODO TESTING
	"fractal_coloring_xyz_000",
	"fractal_coloring_xyz_bias_enabled_false",
	"fractal_coloring_xyz_div_1e13_false",
	"fractal_coloring_xyz_fabs_enabled_false",
	"fractal_coloring_xyz_iter_scale",
	"fractal_coloring_xyz_x_sqrd_enabled_false",
	"fractal_coloring_xyz_y_sqrd_enabled_false",
	"fractal_coloring_xyz_z_sqrd_enabled_false",
	"fractal_coloring_xyzC_111",
	"fresnel_reflectance",
	"inside_coloring",
	"iridescence_enabled",
	"iridescence_intensity",
	"iridescence_subsurface_thickness",
	"is_defined",
	"luminosity_color",
	"luminosity_texture_intensity",
	"luminosity_texture_multiply",
	"luminosity",
	"luminosity_emissive",
	"metallic",
	"name",
	"normal_map_texture_from_bumpmap",
	"normal_map_texture_height",
	"normal_map_texture_invert_green",
	"perlin_noise_enable",
	"perlin_noise_iterations",
	"perlin_noise_period",
	"perlin_noise_position_offset",
	"perlin_noise_rotation",
	"perlin_noise_value_offset",
	"perlin_noise_abs",
	"perlin_noise_color_enable",
	"perlin_noise_color_intensity",
	"perlin_noise_color_invert",
	"perlin_noise_luminosity_enable",
	"perlin_noise_luminosity_intensity",
	"perlin_noise_luminosity_invert",
	"perlin_noise_displacement_enable",
	"perlin_noise_displacement_intensity",
	"perlin_noise_displacement_invert",
	"perlin_noise_reflectance_enable",
	"perlin_noise_reflectance_intensity",
	"perlin_noise_reflectance_invert",
	"perlin_noise_transparency_color_enable",
	"perlin_noise_transparency_color_intensity",
	"perlin_noise_transparency_color_intensity_vol",
	"perlin_noise_transparency_color_invert",
	"perlin_noise_transparency_alpha_enable",
	"perlin_noise_transparency_alpha_intensity",
	"perlin_noise_transparency_alpha_intensity_vol",
	"perlin_noise_transparency_alpha_invert",
	"reflectance",
	"reflections_color",
	"reflectance_texture_intensity",
	"rough_surface",
	"roughness_texture_intensity",
	"shading",
	"specular_color",
	"specular_metallic_roughness",
	"specular_metallic_width",
	"specular_metallic",
	"specular_plastic_enable",
	"specular_width",
	"specular",
	"subsurface_scattering",
	"surface_color",
	"surface_roughness",
	"texture_animation_blend",
	"texture_animation_speed",
	"texture_center",
	"texture_fractalize_cube_size",
	"texture_fractalize_start_iteration",
	"texture_fractalize",
	"texture_mapping_type",
	"texture_rotation",
	"texture_scale",
	"transparency_color",
	"transparency_index_of_refraction",
	"transparency_interior_color",
	"transparency_of_interior",
	"transparency_of_surface",
	"transparency_texture_intensity",
	"transparency_alpha_texture_intensity",
	"transparency_texture_intensity_vol",
	"transparency_alpha_texture_intensity_vol",
	"use_color_texture",
	"use_colors_from_palette",
	"use_diffusion_texture",
	"use_displacement_texture",
	"use_luminosity_texture",
	"use_normal_map_texture",
	"use_reflectance_texture",
	"use_transparency_texture",
	"use_transparency_alpha_texture",
	"use_roughness_texture",
	"surface_gradient_enable",
	"specular_gradient_enable",
	"diffuse_gradient_enable",
	"luminosity_gradient_enable",
	"roughness_gradient_enable",
	"reflectance_gradient_enable",
	"transparency_gradient_enable",
	"surface_color_gradient",
	"specular_gradient",
	"diffuse_gradient",
	"luminosity_gradient",
	"roughness_gradient",
	"reflectance_gradient",
	"transparency_gradient",
};

void cMaterial::setParameters(int _id, const std::shared_ptr<cParameterContainer> materialParam,
	bool loadTextures, bool quiet, bool useNetRender)
{
	id = _id;

	// images of animated textures (image sequences) used for this frame
	const sAnimatedTextureFrames textureFrames =
		AnimatedTextureFrames(materialParam->Get<int>("frame_no"),
			materialParam->Get<double>(Name("texture_animation_speed", id)),
			materialParam->Get<bool>(Name("texture_animation_blend", id)));

	shading = materialParam->Get<float>(Name("shading", id));
	specular = materialParam->Get<float>(Name("specular", id));
	specularWidth = materialParam->Get<float>(Name("specular_width", id));
	specularMetallic = materialParam->Get<float>(Name("specular_metallic", id));
	specularMetallicWidth = materialParam->Get<float>(Name("specular_metallic_width", id));
	specularMetallicRoughness = materialParam->Get<float>(Name("specular_metallic_roughness", id));
	specularColor = toRGBFloat(materialParam->Get<sRGB>(Name("specular_color", id)));
	specularPlasticEnable = materialParam->Get<bool>(Name("specular_plastic_enable", id));
	metallic = materialParam->Get<bool>(Name("metallic", id));
	reflectance = materialParam->Get<float>(Name("reflectance", id));
	luminosity = materialParam->Get<float>(Name("luminosity", id));
	luminosityEmissive = materialParam->Get<float>(Name("luminosity_emissive", id));
	surfaceRoughness = materialParam->Get<float>(Name("surface_roughness", id));
	transparencyIndexOfRefraction =
		materialParam->Get<float>(Name("transparency_index_of_refraction", id));
	transparencyOfInterior = materialParam->Get<float>(Name("transparency_of_interior", id));
	transparencyOfSurface = materialParam->Get<float>(Name("transparency_of_surface", id));
	paletteOffset = materialParam->Get<float>(Name("coloring_palette_offset", id));
	coloring_speed = materialParam->Get<float>(Name("coloring_speed", id));

	color = toRGBFloat(materialParam->Get<sRGB>(Name("surface_color", id)));
	luminosityColor = toRGBFloat(materialParam->Get<sRGB>(Name("luminosity_color", id)));
	transparencyInteriorColor =
		toRGBFloat(materialParam->Get<sRGB>(Name("transparency_interior_color", id)));
	reflectionsColor = toRGBFloat(materialParam->Get<sRGB>(Name("reflections_color", id)));
	transparencyColor = toRGBFloat(materialParam->Get<sRGB>(Name("transparency_color", id)));

	roughSurface = materialParam->Get<bool>(Name("rough_surface", id));

	insideColoringEnable = materialParam->Get<bool>(Name("inside_coloring", id));
	subsurfaceScattering = materialParam->Get<bool>(Name("subsurface_scattering", id));

	gradientSurface.SetColorsFromString(
		materialParam->Get<QString>(Name("surface_color_gradient", id)));
	gradientSpecular.SetColorsFromString(materialParam->Get<QString>(Name("specular_gradient", id)));
	gradientDiffuse.SetColorsFromString(materialParam->Get<QString>(Name("diffuse_gradient", id)));
	gradientLuminosity.SetColorsFromString(
		materialParam->Get<QString>(Name("luminosity_gradient", id)));
	gradientRoughness.SetColorsFromString(
		materialParam->Get<QString>(Name("roughness_gradient", id)));
	gradientReflectance.SetColorsFromString(
		materialParam->Get<QString>(Name("reflectance_gradient", id)));
	gradientTransparency.SetColorsFromString(
		materialParam->Get<QString>(Name("transparency_gradient", id)));

	surfaceGradientEnable = materialParam->Get<bool>(Name("surface_gradient_enable", id));
	specularGradientEnable = materialParam->Get<bool>(Name("specular_gradient_enable", id));
	diffuseGradientEnable = materialParam->Get<bool>(Name("diffuse_gradient_enable", id));
	luminosityGradientEnable = materialParam->Get<bool>(Name("luminosity_gradient_enable", id));
	roughnessGradientEnable = materialParam->Get<bool>(Name("roughness_gradient_enable", id));
	reflectanceGradientEnable = materialParam->Get<bool>(Name("reflectance_gradient_enable", id));
	transparencyGradientEnable = materialParam->Get<bool>(Name("transparency_gradient_enable", id));

	textureCenter = materialParam->Get<CVector3>(Name("texture_center", id));
	textureScale = materialParam->Get<CVector3>(Name("texture_scale", id));
	if (textureScale.x < 1e-20) textureScale.x = 1e-20;
	if (textureScale.y < 1e-20) textureScale.y = 1e-20;
	if (textureScale.z < 1e-20) textureScale.z = 1e-20;

	textureMappingType =
		texture::enumTextureMapping(materialParam->Get<int>(Name("texture_mapping_type", id)));

	fresnelReflectance = materialParam->Get<bool>(Name("fresnel_reflectance", id));
	useColorsFromPalette = materialParam->Get<bool>(Name("use_colors_from_palette", id));

	useColorTexture = materialParam->Get<bool>(Name("use_color_texture", id));
	useDiffusionTexture = materialParam->Get<bool>(Name("use_diffusion_texture", id));
	useLuminosityTexture = materialParam->Get<bool>(Name("use_luminosity_texture", id));
	useDisplacementTexture = materialParam->Get<bool>(Name("use_displacement_texture", id));
	useNormalMapTexture = materialParam->Get<bool>(Name("use_normal_map_texture", id));
	useReflectanceTexture = materialParam->Get<bool>(Name("use_reflectance_texture", id));
	useTransparencyTexture = materialParam->Get<bool>(Name("use_transparency_texture", id));
	useTransparencyAlphaTexture =
		materialParam->Get<bool>(Name("use_transparency_alpha_texture", id));
	useRoughnessTexture = materialParam->Get<bool>(Name("use_roughness_texture", id));
	normalMapTextureFromBumpmap =
		materialParam->Get<bool>(Name("normal_map_texture_from_bumpmap", id));
	normalMapTextureInvertGreen =
		materialParam->Get<bool>(Name("normal_map_texture_invert_green", id));

	colorTextureIntensity = materialParam->Get<float>(Name("color_texture_intensity", id));
	diffusionTextureIntensity = materialParam->Get<float>(Name("diffusion_texture_intensity", id));
	luminosityTextureIntensity = materialParam->Get<float>(Name("luminosity_texture_intensity", id));
	luminosityTextureMultiply = materialParam->Get<bool>(Name("luminosity_texture_multiply", id));
	displacementTextureHeight = materialParam->Get<double>(Name("displacement_texture_height", id));
	normalMapTextureHeight = materialParam->Get<double>(Name("normal_map_texture_height", id));
	reflectanceTextureIntensity =
		materialParam->Get<float>(Name("reflectance_texture_intensity", id));
	transparencyTextureIntensity =
		materialParam->Get<float>(Name("transparency_texture_intensity", id));
	transparencyAlphaTextureIntensity =
		materialParam->Get<float>(Name("transparency_alpha_texture_intensity", id));
	transparencyTextureIntensityVol =
		materialParam->Get<float>(Name("transparency_texture_intensity_vol", id));
	transparencyAlphaTextureIntensityVol =
		materialParam->Get<float>(Name("transparency_alpha_texture_intensity_vol", id));
	roughnessTextureIntensity = materialParam->Get<float>(Name("roughness_texture_intensity", id));

	iridescenceEnabled = materialParam->Get<bool>(Name("iridescence_enabled", id));
	iridescenceIntensity = materialParam->Get<double>(Name("iridescence_intensity", id));

	fakeLights.enabled = materialParam->Get<bool>(Name("fake_lights_enabled", id));
	fakeLights.intensity = materialParam->Get<double>(Name("fake_lights_intensity", id));
	fakeLights.color = toRGBFloat(materialParam->Get<sRGB>(Name("fake_lights_color", id)));
	fakeLights.color2 = toRGBFloat(materialParam->Get<sRGB>(Name("fake_lights_color_2", id)));
	fakeLights.color3 = toRGBFloat(materialParam->Get<sRGB>(Name("fake_lights_color_3", id)));
	fakeLights.color2Enabled = materialParam->Get<bool>(Name("fake_lights_color_2_enabled", id));
	// in the editor color 3 is a part of the group of color 2
	fakeLights.color3Enabled =
		fakeLights.color2Enabled && materialParam->Get<bool>(Name("fake_lights_color_3_enabled", id));
	fakeLights.minIter = materialParam->Get<int>(Name("fake_lights_min_iter", id));
	fakeLights.maxIter = materialParam->Get<int>(Name("fake_lights_max_iter", id));
	fakeLights.relativeCenter = materialParam->Get<bool>(Name("fake_lights_relative_center", id));
	fakeLights.orbitTrap = materialParam->Get<CVector3>(Name("fake_lights_orbit_trap", id));
	fakeLights.mRotRotation.SetRotation2(
		materialParam->Get<CVector3>(Name("fake_lights_orbit_rotation", id)) * M_PI / 180.0);
	fakeLights.shape =
		params::enumFakeLightsShape(materialParam->Get<int>(Name("fake_lights_orbit_trap_shape", id)));
	fakeLights.size = materialParam->Get<double>(Name("fake_lights_orbit_trap_size", id));
	fakeLights.lineLength =
		materialParam->Get<double>(Name("fake_lights_orbit_trap_line_length", id));
	fakeLights.thickness = materialParam->Get<double>(Name("fake_lights_thickness", id));
	iridescenceSubsurfaceThickness =
		materialParam->Get<double>(Name("iridescence_subsurface_thickness", id));

	textureFractalize = materialParam->Get<bool>(Name("texture_fractalize", id));
	textureFractalizeCubeSize = materialParam->Get<double>(Name("texture_fractalize_cube_size", id));
	textureFractalizeStartIteration =
		materialParam->Get<int>(Name("texture_fractalize_start_iteration", id));

	fractalColoring.coloringAlgorithm =
		enumFractalColoring(materialParam->Get<int>(Name("fractal_coloring_algorithm", id)));
	fractalColoring.sphereRadius =
		materialParam->Get<double>(Name("fractal_coloring_sphere_radius", id));
	fractalColoring.lineDirection =
		materialParam->Get<CVector4>(Name("fractal_coloring_line_direction", id));
	fractalColoring.color4dEnabledFalse =
		materialParam->Get<bool>(Name("fractal_coloring_color_4D_enabled_false", id));

	fractalColoring.extraColorOptionsEnabledFalse =
		materialParam->Get<bool>(Name("fractal_coloring_extra_color_options_false", id));
	fractalColoring.colorPreV215False =
		materialParam->Get<bool>(Name("fractal_coloring_color_preV215_false", id));
	fractalColoring.hybridAuxColorScale1 =
		materialParam->Get<double>(Name("fractal_coloring_aux_color_scale1", id));
	fractalColoring.hybridOrbitTrapScale1 =
		materialParam->Get<double>(Name("fractal_coloring_orbit_trap_scale1", id));
	fractalColoring.hybridRadDivDeScale1 =
		materialParam->Get<double>(Name("fractal_coloring_rad_div_de_scale1", id));

	fractalColoring.tempLimitFalse =
		materialParam->Get<bool>(Name("fractal_coloring_temp_limit_false", id)); // tempLimit

	// color by numbers
	fractalColoring.extraColorEnabledFalse =
		materialParam->Get<bool>(Name("fractal_coloring_extra_color_enabled_false", id));

	// Initial Conditions
	fractalColoring.initialColorValue =
		materialParam->Get<double>(Name("fractal_coloring_initial_color_value", id));
	fractalColoring.initCondFalse =
		materialParam->Get<bool>(Name("fractal_coloring_init_cond_enabled_false", id));
	fractalColoring.icRadFalse =
		materialParam->Get<bool>(Name("fractal_coloring_ic_rad_enabled_false", id));
	fractalColoring.icXYZFalse =
		materialParam->Get<bool>(Name("fractal_coloring_ic_xyz_enabled_false", id));
	fractalColoring.icFabsFalse =
		materialParam->Get<bool>(Name("fractal_coloring_ic_fabs_enabled_false", id));
	fractalColoring.icRadWeight =
		materialParam->Get<double>(Name("fractal_coloring_ic_rad_weight", id));
	fractalColoring.xyzC111 = materialParam->Get<CVector3>(Name("fractal_coloring_xyzC_111", id));

	// orbitTrap weight control
	fractalColoring.orbitTrapTrue =
		materialParam->Get<bool>(Name("fractal_coloring_orbit_trap_true", id));
	fractalColoring.orbitTrapWeight =
		materialParam->Get<double>(Name("fractal_coloring_orbit_trap_weight", id));
	// fractalColoring.initialMinimumR =
	// materialParam->Get<double>(Name("fractal_coloring_initial_minimumR", id));

	// aux.color
	fractalColoring.auxColorFalse =
		materialParam->Get<bool>(Name("fractal_coloring_aux_color_false", id));
	fractalColoring.auxColorWeight =
		materialParam->Get<double>(Name("fractal_coloring_aux_color_weight", id));
	fractalColoring.auxColorHybridWeight =
		materialParam->Get<double>(Name("fractal_coloring_aux_color_hybrid_weight", id));
	// radius
	fractalColoring.radFalse =
		materialParam->Get<bool>(Name("fractal_coloring_rad_enabled_false", id));
	fractalColoring.radWeight = materialParam->Get<double>(Name("fractal_coloring_rad_weight", id));
	fractalColoring.radSquaredFalse =
		materialParam->Get<bool>(Name("fractal_coloring_rad_squared_enabled_false", id));
	fractalColoring.radDiv1e13False =
		materialParam->Get<bool>(Name("fractal_coloring_rad_div_1e13_false", id));
	// radius/DE
	fractalColoring.radDivDeFalse =
		materialParam->Get<bool>(Name("fractal_coloring_rad_div_de_enabled_false", id));
	fractalColoring.radDivDeWeight =
		materialParam->Get<double>(Name("fractal_coloring_rad_div_de_weight", id));
	fractalColoring.radDivDeSquaredFalse =
		materialParam->Get<bool>(Name("fractal_coloring_rad_div_de_squared_false", id));
	fractalColoring.radDivDE1e13False =
		materialParam->Get<bool>(Name("fractal_coloring_rad_div_de_1e13_false", id));
	// XYZ bias
	fractalColoring.xyzBiasEnabledFalse =
		materialParam->Get<bool>(Name("fractal_coloring_xyz_bias_enabled_false", id));
	fractalColoring.xyz000 = materialParam->Get<CVector3>(Name("fractal_coloring_xyz_000", id));
	fractalColoring.xyzIterScale =
		materialParam->Get<double>(Name("fractal_coloring_xyz_iter_scale", id));
	fractalColoring.xyzXSqrdFalse =
		materialParam->Get<bool>(Name("fractal_coloring_xyz_x_sqrd_enabled_false", id));
	fractalColoring.xyzYSqrdFalse =
		materialParam->Get<bool>(Name("fractal_coloring_xyz_y_sqrd_enabled_false", id));
	fractalColoring.xyzZSqrdFalse =
		materialParam->Get<bool>(Name("fractal_coloring_xyz_z_sqrd_enabled_false", id));
	fractalColoring.xyzFabsFalse =
		materialParam->Get<bool>(Name("fractal_coloring_xyz_fabs_enabled_false", id));
	fractalColoring.xyzDiv1e13False =
		materialParam->Get<bool>(Name("fractal_coloring_xyz_div_1e13_false", id));

	fractalColoring.iterGroupFalse =
		materialParam->Get<bool>(Name("fractal_coloring_iter_group_enabled_false", id));
	fractalColoring.iterScaleFalse =
		materialParam->Get<bool>(Name("fractal_coloring_iter_scale_enabled_false", id));
	fractalColoring.iterAddScaleTrue =
		materialParam->Get<bool>(Name("fractal_coloring_iter_add_scale_enabled_true", id));
	fractalColoring.iterAddScale =
		materialParam->Get<double>(Name("fractal_coloring_iter_add_scale", id));
	fractalColoring.iterScale = materialParam->Get<double>(Name("fractal_coloring_iter_scale", id));
	fractalColoring.iStartValue = materialParam->Get<int>(Name("fractal_coloring_i_start_value", id));

	// global palette controls
	fractalColoring.globalPaletteFalse =
		materialParam->Get<bool>(Name("fractal_coloring_global_palette_false", id));

	fractalColoring.addEnabledFalse =
		materialParam->Get<bool>(Name("fractal_coloring_add_enabled_false", id));
	fractalColoring.addMax = materialParam->Get<double>(Name("fractal_coloring_add_max", id));
	fractalColoring.addSpread = materialParam->Get<double>(Name("fractal_coloring_add_spread", id));
	fractalColoring.addStartValue =
		materialParam->Get<double>(Name("fractal_coloring_add_start_value", id));

	fractalColoring.parabEnabledFalse =
		materialParam->Get<bool>(Name("fractal_coloring_parab_enabled_false", id));
	fractalColoring.parabScale = materialParam->Get<double>(Name("fractal_coloring_parab_scale", id));
	fractalColoring.parabStartValue =
		materialParam->Get<double>(Name("fractal_coloring_parab_start_value", id));

	fractalColoring.cosEnabledFalse =
		materialParam->Get<bool>(Name("fractal_coloring_cos_enabled_false", id));
	fractalColoring.cosPeriod = materialParam->Get<double>(Name("fractal_coloring_cos_period", id));
	fractalColoring.cosAdd = materialParam->Get<double>(Name("fractal_coloring_cos_add", id));
	fractalColoring.cosStartValue =
		materialParam->Get<double>(Name("fractal_coloring_cos_start_value", id));

	fractalColoring.roundEnabledFalse =
		materialParam->Get<bool>(Name("fractal_coloring_round_enabled_false", id));
	fractalColoring.roundScale = materialParam->Get<double>(Name("fractal_coloring_round_scale", id));

	fractalColoring.maxColorValue =
		materialParam->Get<double>(Name("fractal_coloring_max_color_value", id));
	fractalColoring.minColorValue =
		materialParam->Get<double>(Name("fractal_coloring_min_color_value", id));

	perlinNoiseEnable = materialParam->Get<bool>(Name("perlin_noise_enable", id));
	perlinNoiseIterations = materialParam->Get<int>(Name("perlin_noise_iterations", id));
	perlinNoisePeriod = materialParam->Get<CVector3>(Name("perlin_noise_period", id));
	perlinNoisePositionOffset =
		materialParam->Get<CVector3>(Name("perlin_noise_position_offset", id));
	perlinNoiseValueOffset = materialParam->Get<float>(Name("perlin_noise_value_offset", id));
	perlinNoiseAbs = materialParam->Get<bool>(Name("perlin_noise_abs", id));
	perlinNoiseColorEnable = materialParam->Get<bool>(Name("perlin_noise_color_enable", id));
	perlinNoiseColorIntensity = materialParam->Get<float>(Name("perlin_noise_color_intensity", id));
	perlinNoiseColorInvert = materialParam->Get<bool>(Name("perlin_noise_color_invert", id));
	perlinNoiseLuminosityEnable =
		materialParam->Get<bool>(Name("perlin_noise_luminosity_enable", id));
	perlinNoiseLuminosityIntensity =
		materialParam->Get<float>(Name("perlin_noise_luminosity_intensity", id));
	perlinNoiseLuminosityInvert =
		materialParam->Get<bool>(Name("perlin_noise_luminosity_invert", id));
	perlinNoiseDisplacementEnable =
		materialParam->Get<bool>(Name("perlin_noise_displacement_enable", id));
	perlinNoiseDisplacementIntensity =
		materialParam->Get<float>(Name("perlin_noise_displacement_intensity", id));
	perlinNoiseDisplacementInvert =
		materialParam->Get<bool>(Name("perlin_noise_displacement_invert", id));
	perlinNoiseReflectanceEnable =
		materialParam->Get<bool>(Name("perlin_noise_reflectance_enable", id));
	perlinNoiseReflectanceIntensity =
		materialParam->Get<float>(Name("perlin_noise_reflectance_intensity", id));
	perlinNoiseReflectanceInvert =
		materialParam->Get<bool>(Name("perlin_noise_reflectance_invert", id));
	perlinNoiseTransparencyColorEnable =
		materialParam->Get<bool>(Name("perlin_noise_transparency_color_enable", id));
	perlinNoiseTransparencyColorIntensity =
		materialParam->Get<float>(Name("perlin_noise_transparency_color_intensity", id));
	perlinNoiseTransparencyColorIntensityVol =
		materialParam->Get<float>(Name("perlin_noise_transparency_color_intensity_vol", id));
	perlinNoiseTransparencyColorInvert =
		materialParam->Get<bool>(Name("perlin_noise_transparency_color_invert", id));
	perlinNoiseTransparencyAlphaEnable =
		materialParam->Get<bool>(Name("perlin_noise_transparency_alpha_enable", id));
	perlinNoiseTransparencyAlphaIntensity =
		materialParam->Get<float>(Name("perlin_noise_transparency_alpha_intensity", id));
	perlinNoiseTransparencyAlphaIntensityVol =
		materialParam->Get<float>(Name("perlin_noise_transparency_alpha_intensity_vol", id));
	perlinNoiseTransparencyAlphaInvert =
		materialParam->Get<bool>(Name("perlin_noise_transparency_alpha_invert", id));

	// loads a texture, with blending of two images of an animated texture when needed
	auto loadTexture = [&](const QString &fileParameter, cTexture::enumUseMipmaps mode)
	{
		const QString fileName = materialParam->Get<QString>(Name(fileParameter, id));
		cTexture texture(fileName, mode, textureFrames.first, quiet, useNetRender);
		if (textureFrames.weight > 0.0)
		{
			const cTexture secondTexture(fileName, mode, textureFrames.second, quiet, useNetRender);
			texture.Blend(secondTexture, float(textureFrames.weight), mode);
		}
		return texture;
	};

	if (loadTextures)
	{
		//		if (gNetRender->IsClient())
		//		{
		//			if (useColorTexture)
		//				colorTexture.FromQByteArray(
		//					gNetRender->GetTexture(
		//						materialParam->Get<QString>(Name("file_color_texture", id)), frameNo),
		//					cTexture::useMipmaps);
		//
		//			if (useDiffusionTexture)
		//				diffusionTexture.FromQByteArray(
		//					gNetRender->GetTexture(
		//						materialParam->Get<QString>(Name("file_diffusion_texture", id)), frameNo),
		//					cTexture::useMipmaps);
		//
		//			if (useLuminosityTexture)
		//				luminosityTexture.FromQByteArray(
		//					gNetRender->GetTexture(
		//						materialParam->Get<QString>(Name("file_luminosity_texture", id)), frameNo),
		//					cTexture::useMipmaps);
		//
		//			if (useDisplacementTexture)
		//				displacementTexture.FromQByteArray(
		//					gNetRender->GetTexture(
		//						materialParam->Get<QString>(Name("file_displacement_texture", id)), frameNo),
		//					cTexture::doNotUseMipmaps);
		//
		//			if (useNormalMapTexture)
		//				normalMapTexture.FromQByteArray(
		//					gNetRender->GetTexture(
		//						materialParam->Get<QString>(Name("file_normal_map_texture", id)), frameNo),
		//					cTexture::doNotUseMipmaps);
		//
		//			if (useReflectanceTexture)
		//				reflectanceTexture.FromQByteArray(
		//					gNetRender->GetTexture(
		//						materialParam->Get<QString>(Name("file_reflectance_texture", id)), frameNo),
		//					cTexture::useMipmaps);
		//
		//			if (useTransparencyTexture)
		//				transparencyTexture.FromQByteArray(
		//					gNetRender->GetTexture(
		//						materialParam->Get<QString>(Name("file_transparency_texture", id)), frameNo),
		//					cTexture::useMipmaps);
		//
		//			if (useRoughnessTexture)
		//				roughnessTexture.FromQByteArray(
		//					gNetRender->GetTexture(
		//						materialParam->Get<QString>(Name("file_roughness_texture", id)), frameNo),
		//					cTexture::useMipmaps);
		//		}
		//		else
		//		{
		if (useColorTexture) colorTexture = loadTexture("file_color_texture", cTexture::useMipmaps);

		if (useDiffusionTexture)
			diffusionTexture = loadTexture("file_diffusion_texture", cTexture::useMipmaps);

		if (useLuminosityTexture)
			luminosityTexture = loadTexture("file_luminosity_texture", cTexture::useMipmaps);

		if (useDisplacementTexture)
			displacementTexture = loadTexture("file_displacement_texture", cTexture::doNotUseMipmaps);

		if (useNormalMapTexture)
			normalMapTexture = loadTexture("file_normal_map_texture", cTexture::useMipmaps);

		if (useReflectanceTexture)
			reflectanceTexture = loadTexture("file_reflectance_texture", cTexture::useMipmaps);

		if (useTransparencyTexture)
			transparencyTexture = loadTexture("file_transparency_texture", cTexture::useMipmaps);

		if (useTransparencyAlphaTexture)
			transparencyAlphaTexture =
				loadTexture("file_transparency_alpha_texture", cTexture::useMipmaps);

		if (useRoughnessTexture)
			roughnessTexture = loadTexture("file_roughness_texture", cTexture::useMipmaps);
		//		}
	}

	rotMatrixTexture.SetRotation2(
		materialParam->Get<CVector3>(Name("texture_rotation", id)) / 180.0 * M_PI);
	rotMatrixPerlinNoise.SetRotation2(
		materialParam->Get<CVector3>(Name("perlin_noise_rotation", id)) / 180.0 * M_PI);
}

void CreateMaterialsVector(const std::shared_ptr<cParameterContainer> params,
	std::vector<cMaterial> *materials, bool loadTextures, bool quiet, bool useNetRender)
{
	materials->clear();

	// First pass: find the maximum material index
	int maxIndex = 0;
	QList<QString> listOfParameters = params->GetListOfParameters();
	for (auto const &parameterName : listOfParameters)
	{
		if (parameterName.left(3) == "mat")
		{
			int positionOfDash = parameterName.indexOf('_');
			int matIndex = parameterName.mid(3, positionOfDash - 3).toInt();
			if (parameterName.mid(positionOfDash + 1) == "is_defined")
			{
				if (matIndex > maxIndex) maxIndex = matIndex;
			}
		}
	}

	// Ensure material 1 is always defined (default fractal material)
	bool mat1IsDefined = false;
	for (auto const &parameterName : listOfParameters)
	{
		if (parameterName.left(8) == "mat1_is_")
		{
			mat1IsDefined = true;
			break;
		}
	}
	if (maxIndex >= 1 && !mat1IsDefined)
	{
		InitMaterialParams(1, params);
		params->Set("mat1_is_defined", true);
		// Refresh the parameter list to include newly added mat1_* parameters
		listOfParameters = params->GetListOfParameters();
	}

	// Resize to hold all indices; gaps are filled with default-constructed cMaterial
	materials->resize(maxIndex + 1);

	// Second pass: populate defined materials at their correct index
	for (auto const &parameterName : listOfParameters)
	{
		if (parameterName.left(3) == "mat")
		{
			int positionOfDash = parameterName.indexOf('_');
			int matIndex = parameterName.mid(3, positionOfDash - 3).toInt();
			if (parameterName.mid(positionOfDash + 1) == "is_defined")
			{
				(*materials)[matIndex] = cMaterial(matIndex, params, loadTextures, quiet, useNetRender);
			}
		}
	}
}
