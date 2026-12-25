/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2014-21 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * cSettings class - loading / saving settings
 *
 * cSettings can transpose program internal settings to settings string and vice versa.
 * It has also methods to [load / save] [from / to] [clipboard / string / file]
 *
 * The implementation of this class is split into two translation units:
 *  - settings.cpp               - text creation, file / clipboard / string I/O,
 *                                 line and frame decoding
 *  - settings_compatibility.cpp - Compatibility / Compatibility2 / Compatibility3
 *                                 handlers for older settings file versions
 * Both implement the same class declared here. The migration of the legacy flat format
 * to the objects tree is delegated to a separate collaborator: cObjectsTreeMigrator
 * (objects_tree_migrator.hpp).
 */

#ifndef MANDELBULBER2_SRC_SETTINGS_HPP_
#define MANDELBULBER2_SRC_SETTINGS_HPP_

#include <memory>

#include <QDateTime>
#include <QHash>
#include <QMultiHash>
#include <QString>
#include <QStringList>
#include <QVector>

#include "multi_val.hpp"
#include "object_node_type.h"
#include "objects_tree_migrator.hpp"
// forward declarations
class cParameterContainer;
class cFractalContainer;
class cAnimationFrames;
class cKeyframes;

class cSettings
{
public:
	enum enumFormat
	{
		formatFullText,
		formatCondensedText,
		formatAppSettings,
		formatNetRender
	};

	cSettings(enumFormat _format);
	size_t CreateText(std::shared_ptr<const cParameterContainer> par,
		std::shared_ptr<const cFractalContainer> fractPar,
		std::shared_ptr<cAnimationFrames> frames = nullptr,
		std::shared_ptr<cKeyframes> keyframes = nullptr);
	bool SaveToFile(QString filename) const;
	void SaveToClipboard() const;
	bool LoadFromFile(QString filename);
	bool LoadFromString(const QString &_settingsText);
	bool LoadFromClipboard();
	bool Decode(std::shared_ptr<cParameterContainer> par, std::shared_ptr<cFractalContainer> fractPar,
		std::shared_ptr<cAnimationFrames> frames = nullptr,
		std::shared_ptr<cKeyframes> keyframes = nullptr);
	QString GetHashCode() const { return hash.toHex(); }
	void BeQuiet(bool _quiet) { quiet = _quiet; }
	QString GetSettingsText() const;
	void SetListOfParametersToProcess(const QStringList &list) { listOfParametersToProcess = list; }
	void SetListAppSettings(const QStringList &list) { listOfAppSettings = list; }
	void SetFractalFormulaIndex(int _formulaIndex) { forcedFractalFormulaIndex = _formulaIndex; }
	static QString AddAuthorTextToDescription(
		const QString &description, const QString &authorText, const QDateTime &dateTime);

private:
	QString CreateHeader() const;
	void DecodeHeader(QStringList &separatedText);
	QString CreateOneLine(std::shared_ptr<const cParameterContainer> par, QString name) const;
	bool DecodeOneLine(std::shared_ptr<cParameterContainer> par, QString line);
	static bool CheckSection(QString text, QString &section);
	void Compatibility(QString &name, QString &value) const;
	void Compatibility2(
		std::shared_ptr<cParameterContainer> par, std::shared_ptr<cFractalContainer> fract);
	void Compatibility3(const std::shared_ptr<cKeyframes> &keyframes,
		const std::shared_ptr<cParameterContainer> &par,
		const std::shared_ptr<cFractalContainer> &fractPar);

	// Applies a journal-declared value converter to a raw animation cell string before it
	// is parsed into the parameter type (deferred animation decode, variant C2 / F4).
	QString ApplyLegacyAnimValue(eAnimValueConv conv, const QString &cell, const sAnimTarget &target,
		const cParameterContainer &baseline, const QHash<QString, double> &rowValues) const;
	// Migration of the legacy flat format (files up to v2.34) to the objects tree is not
	// part of this class anymore: it lives in cObjectsTreeMigrator
	// (objects_tree_migrator.hpp). The handlers above only drive it, feeding it the
	// containers and a sLegacyMigrationContext built from settingsText / fileVersion.
	void PreCompatibilityMaterials(int matIndex, std::shared_ptr<cParameterContainer> par);

	// Structural legacy-parameter mappings recorded by the pre-2.35 objects-tree migration
	// (produced in Compatibility2()). Consumed by the deferred animation section decode to
	// re-target [keyframes]/[frames] columns to the live node_* parameters (plan variant C2).
	QVector<sParamMove> migrationJournal;

public:
	// Test/diagnostic access to the migration journal (populated after Decode for <2.35 files).
	const QVector<sParamMove> &getMigrationJournal() const { return migrationJournal; }

private:
	void CreateAnimationString(
		QString &text, const QString &headerText, const std::shared_ptr<cAnimationFrames> frames) const;

	// NOTE (checklist F4.5/F4.11, decision D-005): the old DecodeFramesHeader/DecodeFramesLine
	// pair and the ConvertLegacyAnimationParamName() name table are removed. The pre-migration
	// column registration + per-row Compatibility2() replay they implemented caused defects
	// D1/D2/D5; the sections are now decoded after migration by DecodeAnimationSection() below,
	// mapping columns through the migration journal instead of a duplicated static table.

	// === Deferred animation section decode (plan variant C2, checklist F4) ===
	// Raw [frames]/[keyframes] lines are buffered during the Decode() line loop (with file
	// line numbers for diagnostics) and processed only after Compatibility2() has migrated
	// the containers, so every column can be mapped directly onto a live 2.35 parameter.
	struct sPendingAnimLine
	{
		int fileLine;
		QString text;
	};
	QList<sPendingAnimLine> pendingFramesLines;
	QList<sPendingAnimLine> pendingKeyframeLines;

	// One resolved destination of a source column group during the animation pass.
	struct sAnimDst
	{
		sAnimTarget target;
		int trackIndex = -1; // index in cAnimationFrames::listOfParameters after registration
		parameterContainer::enumVarType varType = parameterContainer::typeNull;
	};

	// One header column group (merged vector/RGB components) and its destination tracks.
	struct sAnimColGroup
	{
		int firstCol = 0; // index of the first source column in the header row
		int colCount = 1; // number of source columns consumed by the group
		QString oldFull;	// merged source full name ("main_julia_c_3")
		// typeNull: single scalar/bool/string column; typeVector3/4/Rgb: merged component group
		parameterContainer::enumVarType srcType = parameterContainer::typeNull;
		QList<sAnimDst> dsts;
		bool rejected = false;
		// light alpha/beta fan-in (F4.9): this pair group writes CVector3 x/y into the target
		int fanInRole = 0;		 // 0 none, 1 alpha (x), 2 beta (y)
		int fanInPartner = -1; // index of the partner group (beta for the alpha group)
	};

	// Animation journal self-mappings appended by Compatibility2(): these carry the
	// VALUE converter ids for parameters whose destination name is unchanged.
	// addAnimConv: if the key already has a structural record, stamp the converter onto
	// its (identity) targets; otherwise create a self-mapping record.
	void addAnimConv(const QString &container, const QString &name, eAnimValueConv conv);
	// addAnimRenamed: record a rename (with optional converter), replacing any record.
	void addAnimRenamed(const QString &container, const QString &oldName, const QString &newContainer,
		const QString &newName, eAnimValueConv conv = eAnimValueConv::identity);
	// addAnimDrop: mark the key as dropped, replacing any record.
	void addAnimDrop(const QString &container, const QString &oldName);

	// Processes one buffered section: maps the header columns with the migration journal,
	// registers the destination tracks, decodes the data rows (with value conversion) and
	// applies the interpolation row. Returns false only for structural format errors.
	bool DecodeAnimationSection(const QList<sPendingAnimLine> &lines,
		std::shared_ptr<cParameterContainer> par, std::shared_ptr<cFractalContainer> fractPar,
		std::shared_ptr<cAnimationFrames> frames);

	// Resolves one legacy column base name to its post-migration destinations by
	// transitive composition over the migration journal (depth-limited, cycle-safe).
	// known = false means the journal has no record for this name at all.
	QList<sAnimTarget> resolveLegacyAnimTargets(
		const QString &container, const QString &param, bool &known) const;

	// Rewrites the animsound_* parameter key of a raw buffered line according to the
	// collected track map; returns all lines to decode (fan-out duplicates the line for
	// every destination; unknown keys are returned unchanged).
	QStringList rewriteAnimSoundLine(const QString &line) const;

	// old merged track name (container_param) -> new full name(s) collected during the
	// section decode; used to rewrite animsound_* keys
	QMultiHash<QString, QString> legacyTrackRenames;

	// full rejected/discarded legacy column names for the summary warning (F5.5)
	QStringList rejectedAnimColumns;

	static QString everyLocaleDouble(QString txt);

	static bool CheckIfMaterialsAreDefined(std::shared_ptr<cParameterContainer> par);

	QString CompressAndCode(const QString &text) const;
	QString DecodeAndDecompress(const QString &text) const;

	enumFormat format;
	QString settingsText;

	bool textPrepared;
	bool quiet;
	double appVersion;
	double fileVersion;
	QByteArray hash;
	QStringList listOfLoadedPrimitives;
	QStringList listOfParametersToProcess;
	QStringList listOfAppSettings;
	int forcedFractalFormulaIndex;

	QList<QString> linesWithSoundParameters;
	bool foundAnimSoundParameters;
};

#endif /* MANDELBULBER2_SRC_SETTINGS_HPP_ */
