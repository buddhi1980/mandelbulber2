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
#include <QString>
#include <QStringList>

#include "object_node_type.h"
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
	void Compatibility2(std::shared_ptr<cParameterContainer> par,
		std::shared_ptr<cFractalContainer> fract, bool migrateObjectsTree = true);
	void Compatibility3(const std::shared_ptr<cKeyframes> &keyframes,
		const std::shared_ptr<cParameterContainer> &par,
		const std::shared_ptr<cFractalContainer> &fractPar);
	// Migration of the legacy flat format (files up to v2.34) to the objects tree is not
	// part of this class anymore: it lives in cObjectsTreeMigrator
	// (objects_tree_migrator.hpp). The handlers above only drive it, feeding it the
	// containers and a sLegacyMigrationContext built from settingsText / fileVersion.
	void PreCompatibilityMaterials(int matIndex, std::shared_ptr<cParameterContainer> par);
	static QString ConvertLegacyAnimationParamName(const QString &oldName);

	void CreateAnimationString(
		QString &text, const QString &headerText, const std::shared_ptr<cAnimationFrames> frames) const;

	bool DecodeFramesHeader(QString line, std::shared_ptr<cParameterContainer> par,
		std::shared_ptr<cFractalContainer> fractPar, std::shared_ptr<cAnimationFrames> frames);
	bool DecodeFramesLine(QString line, std::shared_ptr<cParameterContainer> par,
		std::shared_ptr<cFractalContainer> fractPar, std::shared_ptr<cAnimationFrames> frames);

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
	int csvNoOfColumns;
	QStringList listOfLoadedPrimitives;
	QStringList listOfParametersToProcess;
	QStringList listOfAppSettings;
	int forcedFractalFormulaIndex;

	QList<QString> linesWithSoundParameters;
	bool foundAnimSoundParameters;
	// The legacy flat-file migration to the objects tree must run once per load.
	// Compatibility2() is also called for every animation frame (thousands of
	// times for long flights), and rerunning the migrator there made opening
	// such files take tens of seconds.
	bool legacyObjectsTreeMigrated;
};

#endif /* MANDELBULBER2_SRC_SETTINGS_HPP_ */
