/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2014-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * cObjectsTreeMigrator - migration of the legacy flat settings format to the objects tree
 *
 * Settings files up to v2.34 stored fractals and primitives as flat parameter lists
 * (formula_N, primitive_type_N_*, boolean_operator_N). This class rebuilds them as the
 * node hierarchy used since v2.35: it creates node definitions, maps the legacy boolean
 * operators onto node types, copies the formula and primitive transforms onto the nodes
 * and flattens nested booleanAdd groups.
 *
 * The class owns the whole migration: cSettings only feeds it the containers and the
 * sLegacyMigrationContext, and calls the helpers which have to run while an old file is
 * still being decoded (the temporary legacy parameters and the per-fractal name resolution).
 */

#ifndef MANDELBULBER2_SRC_OBJECTS_TREE_MIGRATOR_HPP_
#define MANDELBULBER2_SRC_OBJECTS_TREE_MIGRATOR_HPP_

#include <memory>

#include <QList>
#include <QString>
#include <QStringList>

#include "object_node_type.h"

// forward declarations
class cParameterContainer;
class cFractalContainer;

/**
 * Data from the settings file which the migration needs on top of the parameter containers.
 * Both members refer to data owned by the cSettings instance which performs the migration,
 * so the context stays valid for the whole duration of the cObjectsTreeMigrator object.
 */
struct sLegacyMigrationContext
{
	sLegacyMigrationContext(const QString &_rawSettingsText, double _fileVersion)
			: rawSettingsText(_rawSettingsText), fileVersion(_fileVersion)
	{
	}

	// verbatim settings text, scanned to tell "parameter was in the file" from
	// "parameter was injected with a default value during decode"
	const QString &rawSettingsText;

	// version declared by the file header; gates the pre-v2.29 and pre-v2.35 branches
	double fileVersion;
};

/**
 * Identifies the value converter to apply to animation cells when a legacy [keyframes]
 * column is re-targeted by the migration journal. The converters themselves live in
 * settings_compatibility.cpp and are shared with the plain-parameter import (single
 * source of truth). The mapping enum -> function is fixed; new entries must be appended.
 */
enum class eAnimValueConv : int
{
	identity = 0,
	vector3ToScalarX,							 // legacy vector scale -> scalar node scale (take .x)
	fovLegacyToDegrees,						 // pre-2.21 fov factor -> degrees (depends on perspective_type)
	lightIntensityLegacy,					 // pre-2.25 aux light intensity / 4
	lightSizeLegacy,							 // pre-2.25 aux light size * 2
	volumetricVisibilityRenorm,		 // pre-2.25 volumetric_visibility / intensity
	light1IntensityByFogBoost,		 // pre-2.28 light1 intensity / iteration fog boost
	paletteToGradientString,			 // pre-2.19 flat palette string -> gradient string
	paletteOffsetLegacy,					 // pre-2.19 coloring_palette_offset rescaling
	paletteSpeedLegacy,						 // pre-2.19 coloring_speed rescaling
	deltaDEFunctionSwap,					 // pre-2.09 delta_DE_function values 0 <-> 2
	deltaDEFunctionNormalize,			 // pre-2.07 non-linear DE function -> logarithmic
	constantFactorScalarToTriplet, // pre-2.05 scalar fractal_constant_factor -> vector
	randomLightsColorType,				 // pre-2.28 random_lights_one_color_enable -> coloring type
	waterRelativeAmplitude,				 // pre-2.13 water amplitude -> relative amplitude (/ length)
};

/**
 * One destination of a re-targeted animation track: which live parameter in which
 * container the old column's cells should be written to, and how the cell values
 * must be converted on the way.
 */
struct sAnimTarget
{
	sAnimTarget() = default;
	sAnimTarget(const QString &_containerName, const QString &_parameterName,
		eAnimValueConv _valueConv = eAnimValueConv::identity)
			: containerName(_containerName), parameterName(_parameterName), valueConv(_valueConv)
	{
	}

	// destination container as used by cAnimationFrames: "main" or "fractal0".."fractal8"
	QString containerName;

	// destination parameter name inside that container (e.g. "node_0002_position")
	QString parameterName;

	// converter applied to cell values before storing them in the destination
	eAnimValueConv valueConv = eAnimValueConv::identity;
};

/**
 * Journal record produced by cObjectsTreeMigrator: one legacy parameter (identified by
 * the container + name exactly as written in a pre-2.35 file) and the list of new-format
 * destinations its animation track has to be mapped to. An empty target list means the
 * parameter was dropped by the migration without a successor. Entries are recorded for
 * every visited slot/primitive regardless of isDefaultValue() gating, so the mapping is
 * a function of the tree structure, not of the file content.
 */
struct sParamMove
{
	// source container as written in the file: usually "main", sometimes "fractalK"
	QString oldContainerName;

	// legacy parameter name including the slot/primitive suffix, e.g. "julia_mode_3"
	QString oldParameterName;

	// destinations; more than one means fan-out, none means "no successor"
	QList<sAnimTarget> targets;
};

class cObjectsTreeMigrator
{
public:
	explicit cObjectsTreeMigrator(const sLegacyMigrationContext &_context);

	// Recognizes the temporary legacy parameter names (per-fractal variants and other
	// names which only exist while an old file is being migrated). Used by
	// cSettings::DecodeOneLine() to ignore them in files which are not migrated.
	static bool IsTemporaryLegacyParamName(const QString &name);

	// Reserve the temporary legacy parameters in the containers before decoding starts,
	// so that the decode loop has somewhere to store the values read from an old file.
	static void InjectTemporaryLegacyBooleanParams(std::shared_ptr<cParameterContainer> par);
	static void InjectTemporaryLegacyFractalParams(std::shared_ptr<cParameterContainer> par);
	static void InjectTemporaryLegacyFormulaTransformParams(
		std::shared_ptr<cFractalContainer> fractPar);
	static void InjectTemporaryLegacyFormulaMaterialIdParams(
		std::shared_ptr<cParameterContainer> par);
	static void InjectTemporaryLegacyPrimitiveTransformParams(
		std::shared_ptr<cParameterContainer> par, int primitiveIndex);
	static void InjectTemporaryLegacyPrimitiveNodeParams(
		std::shared_ptr<cParameterContainer> par, const QString &primitiveFullName);

	// Resolves a legacy flat per-fractal name (e.g. "formula_2") into the base parameter
	// name and the fractal container it belongs to. Returns false if the line is not such
	// a legacy name. resolvedLine / targetContainer are output only when true is returned.
	static bool TryResolveLegacyFractalParam(const QString &decodeLine,
		std::shared_ptr<cParameterContainer> par, std::shared_ptr<cFractalContainer> fractPar,
		QString &resolvedLine, std::shared_ptr<cParameterContainer> &targetContainer);

	// Builds the node hierarchy out of the legacy flat parameters. Needs the migration
	// context: the raw settings text distinguishes explicit values from injected defaults
	// and the file version selects the legacy semantics to emulate.
	void MigrateToObjectsTree(std::shared_ptr<cParameterContainer> par,
		std::shared_ptr<cFractalContainer> fract, int &nextGroupObjectId);

	// Removes nested booleanAdd groups: their leaves are reparented onto a single new
	// booleanAdd root, which produces the same geometry with a simpler tree.
	static void FlattenBooleanAddGroups(
		std::shared_ptr<cParameterContainer> par, int &nextGroupObjectId);

	// Creates objects-tree nodes for light sources defined only by lightN_* parameters
	// (settings files < 2.36). For every light with lightN_is_defined == true and no
	// matching light node, appends a leaf node of type enumNodeType::light at the World
	// root with an identity transform and objectId = light number, so the effective light
	// geometry (worldMatrix * lightN_position offset) is identical to the pre-tree model.
	// Normalizes the enable state: node_XXXX_enabled takes the old lightN_enabled value,
	// then lightN_enabled is set to true (the tree checkbox becomes the master switch).
	static void CreateLightNodesForLegacyLights(std::shared_ptr<cParameterContainer> par);

	// Primitive params which are migrated into node params have to be removed once the
	// migration is done, also when the file turns out to need no migration at all.
	static void DeleteTemporaryLegacyPrimitiveTransformParams(
		std::shared_ptr<cParameterContainer> par);
	static void DeleteTemporaryLegacyPrimitiveNodeParams(std::shared_ptr<cParameterContainer> par);

	// Structural mappings recorded by the migration (F2 of the animation import plan).
	// Valid only after MigrateToObjectsTree() ran; consumed by the deferred animation
	// section decode to re-target [keyframes]/[frames] columns of pre-2.35 files.
	const QVector<sParamMove> &GetParamMoves() const { return paramMoves; }

	// Writes the journal to the log for diagnostics and test comparisons.
	void DumpParamMoves() const;

private:
	// Journal helpers. addMoveTarget() registers one destination for a legacy key;
	// appendFanOut distinguishes intentional fan-out (true: destinations accumulate)
	// from re-decisions of the migration (false: the destination list is replaced,
	// so a later, authoritative pass overrides an earlier provisional one).
	void addMoveTarget(const QString &oldContainer, const QString &oldName, const sAnimTarget &target,
		bool appendFanOut);

	// Registers a legacy parameter as dropped (no destination in 2.35+).
	void addNoTargetMove(const QString &oldContainer, const QString &oldName);

	// Drops the destinations of an already registered legacy parameter.
	void removeMove(const QString &oldContainer, const QString &oldName);
	void removeMoveToContainer(
		const QString &oldContainer, const QString &oldName, const QString &targetContainer);

	// Convenience: the "node_XXXX_*" parameters all live in the main container.
	static sAnimTarget nodeTarget(
		int nodeId, const QString &parameterName, eAnimValueConv valueConv = eAnimValueConv::identity);

	// Convenience: destination inside a per-fractal container (0-based index).
	static sAnimTarget fractalTarget(int fractalIndex, const QString &parameterName,
		eAnimValueConv valueConv = eAnimValueConv::identity);

	static QStringList GetLegacyPrimitiveTypes();

	// Moves the flat per-fractal parameters into the per-formula containers. Records the
	// corresponding animation-track mappings in the journal.
	void MigrateLegacyParamsToFractal(
		std::shared_ptr<cParameterContainer> par, std::shared_ptr<cFractalContainer> fract);

	// Drops the temporary parameters injected before decoding once they are consumed.
	static void DeleteTemporaryLegacyBooleanParams(std::shared_ptr<cParameterContainer> par);
	static void DeleteTemporaryLegacyFractalParams(std::shared_ptr<cParameterContainer> par);
	static void DeleteTemporaryLegacyFormulaTransformParams(
		std::shared_ptr<cFractalContainer> fractPar);
	static void DeleteTemporaryLegacyFormulaMaterialIdParams(
		std::shared_ptr<cParameterContainer> par);

	// node hierarchy helpers
	static QString GetFormulaName(int formulaEnum);
	static enumNodeType ToNodeType(int boolOp);
	static enumNodeType PrimitiveOpToNodeType(int boolOp);
	static QString MakeNodeDefinition(const QString &formulaName, int nodeId, enumNodeType type,
		int parentId, int objectId, int displayOrder = 0);
	static QString NodePrefix(int nodeId);
	static QString NodeDefinitionParam(int nodeId);
	static void SetNodeParent(std::shared_ptr<cParameterContainer> par, int nodeId, int parentId);
	// The Copy* helpers migrate values onto a node and record in the journal how the legacy
	// animation columns of the source parameters must be re-targeted. The slot/node ids are
	// needed only for the journal keys (1-based legacy slot as written in the file).
	void CopyFormulaTransform(std::shared_ptr<cParameterContainer> par, const QString &prefix,
		std::shared_ptr<cParameterContainer> fracPar, int legacySlot, int nodeId);
	void CopyPrimitiveTransform(std::shared_ptr<cParameterContainer> par,
		const QString &primitiveFullName, const QString &prefix, int nodeId);
	void CopyPrimitiveSmoothDECombine(std::shared_ptr<cParameterContainer> par,
		const QString &primitiveFullName, const QString &prefix, int nodeId);
	void CopyPrimitiveNodeParams(std::shared_ptr<cParameterContainer> par,
		const QString &primitiveFullName, const QString &prefix, int nodeId);
	void CopyOneFractalParams(
		std::shared_ptr<cParameterContainer> par, const QString &prefix, int formulaIndex, int nodeId);
	void CopyFractalParams(
		std::shared_ptr<cParameterContainer> par, const QString &prefix, int nodeId);
	void RegisterLegacyGlobalFractalMoves(std::shared_ptr<cParameterContainer> par, int nodeId);
	static QList<int> GetEnabledFractals(std::shared_ptr<cFractalContainer> fract);
	static bool GetFractalEnableFlag(std::shared_ptr<cParameterContainer> par,
		std::shared_ptr<cFractalContainer> fract, int fractalIndex);

	sLegacyMigrationContext context;

	// structural mappings recorded during migration (see sParamMove)
	QVector<sParamMove> paramMoves;
};

#endif /* MANDELBULBER2_SRC_OBJECTS_TREE_MIGRATOR_HPP_ */
