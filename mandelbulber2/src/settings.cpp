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
 * cSettings class - loading / saving settings
 *
 * cSettings can transpose program internal settings to settings string and vice versa.
 * It has also methods to [load / save] [from / to] [clipboard / string / file]
 */

#include "settings.hpp"

#include <algorithm>

#include <QClipboard>
#include <QCryptographicHash>
#include <QRegularExpression>
#include <QSet>

#include "animation_frames.hpp"
#include "error_message.hpp"
#include "fractal_container.hpp"
#include "fractal_enums.h"
#include "initparameters.hpp"
#include "keyframes.hpp"
#include "light.h"
#include "lights.hpp"
#include "material.h"
#include "object_node_type.h"
#include "objects_tree_migrator.hpp"
#include "primitives.h"
#include "projection_3d.hpp"
#include "system.hpp"
#include "system_data.hpp"
#include "write_log.hpp"

#include "formula/definition/all_fractal_list.hpp"

// A semicolon or a line end inside a text would end the value in the settings file. Only such
// texts are encoded, so all others are written as before.
static const QString encodedTextPrefix("encoded:");

static QString EncodeText(const QString &text)
{
	if (!text.contains(';') && !text.contains('\n') && !text.contains('\r')
			&& !text.startsWith(encodedTextPrefix))
		return text;
	return encodedTextPrefix + QString::fromLatin1(text.toUtf8().toPercentEncoding());
}

static QString DecodeText(const QString &text)
{
	if (!text.startsWith(encodedTextPrefix)) return text;
	return QString::fromUtf8(
		QByteArray::fromPercentEncoding(text.mid(encodedTextPrefix.length()).toLatin1()));
}

/**
 * Construct cSettings with the specified output format.
 * Initializes all member variables to their default values.
 */
cSettings::cSettings(enumFormat _format)
{
	format = _format;
	settingsText.clear();
	textPrepared = false;
	appVersion = MANDELBULBER_VERSION;
	fileVersion = 0;
	quiet = false;
	foundAnimSoundParameters = false;
	forcedFractalFormulaIndex = -1;
}

/**
 * Serialize internal settings (parameters, fractal config, animations) into a text representation.
 * The output follows an INI-like format with sections [main_parameters], [fractal_N], [frames],
 * etc. A MD4 hash of the content (excluding the header) is computed for thumbnail generation.
 *
 * Returns the number of characters written to settingsText.
 */
size_t cSettings::CreateText(std::shared_ptr<const cParameterContainer> par,
	std::shared_ptr<const cFractalContainer> fractPar, std::shared_ptr<cAnimationFrames> frames,
	std::shared_ptr<cKeyframes> keyframes)
{
	WriteLog("Create settings text", 3);
	settingsText.clear();
	QString header = CreateHeader();
	settingsText += header;

	// Write description section if present and format supports it
	if ((format == formatFullText || format == formatCondensedText) && par->IfExists("description")
			&& par->Get<QString>("description") != "")
	{
		settingsText += "[description]\n";
		settingsText += par->Get<QString>("description") + "\n";
	}
	settingsText += "[main_parameters]\n";

	// Iterate over all main parameters and serialize them
	QList<QString> parameterList = par->GetListOfParameters();
	for (auto &parameterNameFromList : parameterList)
	{
		if (parameterNameFromList == "description") continue;

		// Selective saving: only include parameters in the allowlist
		if (!listOfParametersToProcess.isEmpty())
		{
			if (!listOfParametersToProcess.contains(QString("main_") + parameterNameFromList)) continue;
		}
		settingsText += CreateOneLine(par, parameterNameFromList);
	}

	// Serialize fractal parameters and animation data (not needed for app settings)
	if (format != formatAppSettings)
	{
		if (fractPar)
		{
			for (int f = 0; f < fractPar->size(); f++)
			{
				QList<QString> parameterListFractal = fractPar->at(f)->GetListOfParameters();
				QString fractalSettingsText = "";
				for (const auto &parameterNameFromFractal : parameterListFractal)
				{
					// Selective saving for fractal parameters
					if (!listOfParametersToProcess.isEmpty())
					{
						if (!listOfParametersToProcess.contains(
									QString("fractal%1_").arg(f) + parameterNameFromFractal))
							continue;
					}
					fractalSettingsText += CreateOneLine(fractPar->at(f), parameterNameFromFractal);
				}
				if (fractalSettingsText.length() > 0)
				{
					settingsText += "[fractal_" + QString::number(f + 1) + "]\n";
					settingsText += fractalSettingsText;
				}
				parameterListFractal.clear();
			}
		}

		// Serialize animation frames and keyframes (only for full/condensed formats)
		if (listOfParametersToProcess.isEmpty())
		{
			CreateAnimationString(settingsText, QString("frames"), frames);
			CreateAnimationString(settingsText, QString("keyframes"), keyframes);
		}
	}
	textPrepared = true;

	// Compute MD4 hash of settings content (excluding header) for thumbnail generation
	QCryptographicHash hashCrypt(QCryptographicHash::Md4);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
	QStringRef settingTextWithoutHeader(
		&settingsText, header.length(), settingsText.length() - header.length());
#else
	QStringView settingTextWithoutHeader =
		QStringView(settingsText).sliced(header.length(), settingsText.length() - header.length());
#endif

	hashCrypt.addData(settingTextWithoutHeader.toLocal8Bit());
	hash = hashCrypt.result();

	WriteLogString("Settings text prepared", settingsText, 3);

	return size_t(settingsText.size());
}

/**
 * Serialize animation frames or keyframes data into CSV-like text.
 * Each frame is written as a semicolon-separated row with parameter values.
 * For keyframes, an additional interpolation row is appended after all frames.
 */
void cSettings::CreateAnimationString(
	QString &text, const QString &headerText, const std::shared_ptr<cAnimationFrames> frames) const
{
	if (frames && frames->GetNumberOfFrames() > 0)
	{
		// Write section header
		text += "[" + headerText + "]\n";

		// Build CSV column headers (frame index, framesPerKeyframe, parameter columns)
		QList<cAnimationFrames::sParameterDescription> parameterList =
			frames->GetListOfUsedParameters();
		text += "frame;";
		text += "framesPerKeyframe;";

		// Write parameter column headers with type-specific suffixes (_x/_y/_z for vectors, _R/_G/_B
		// for RGB)
		for (int i = 0; i < parameterList.size(); ++i)
		{
			if (parameterList[i].varType == parameterContainer::typeVector3)
			{
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_x;";
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_y;";
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_z";
			}
			else if (parameterList[i].varType == parameterContainer::typeVector4)
			{
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_x;";
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_y;";
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_z;";
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_w";
			}
			else if (parameterList[i].varType == parameterContainer::typeRgb)
			{
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_R;";
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_G;";
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName + "_B";
			}
			else
			{
				text += parameterList[i].containerName + "_" + parameterList[i].parameterName;
			}

			if (i != parameterList.size() - 1)
			{
				text += ";";
			}
		}
		text += "\n";

		// Serialize each frame as a CSV row
		for (int f = 0; f < frames->GetNumberOfFrames(); ++f)
		{
			text += QString::number(f) + ";";
			text += QString::number(frames->GetFrame(f).numberOfSubFrames) + ";";

			for (int i = 0; i < parameterList.size(); ++i)
			{
				if (frames->GetFrame(f).parameters.IsEmpty(
							parameterList[i].containerName + "_" + parameterList[i].parameterName))
				{
					// Write empty columns for unset parameters
					switch (parameterList[i].varType)
					{
						case parameterContainer::typeVector3:
						case parameterContainer::typeRgb: text += ";;"; break;

						case parameterContainer::typeVector4: text += ";;;"; break;
						default: text += ""; break;
					}
				}
				else
				{
					// Serialize parameter value based on its type
					if (parameterList[i].varType == parameterContainer::typeVector3)
					{
						CVector3 val = frames->GetFrame(f).parameters.Get<CVector3>(
							parameterList[i].containerName + "_" + parameterList[i].parameterName);
						text += QString("%L1").arg(val.x, 0, 'g', 15) + ";";
						text += QString("%L1").arg(val.y, 0, 'g', 15) + ";";
						text += QString("%L1").arg(val.z, 0, 'g', 15);
					}
					else if (parameterList[i].varType == parameterContainer::typeVector4)
					{
						CVector4 val = frames->GetFrame(f).parameters.Get<CVector4>(
							parameterList[i].containerName + "_" + parameterList[i].parameterName);
						text += QString("%L1").arg(val.x, 0, 'g', 15) + ";";
						text += QString("%L1").arg(val.y, 0, 'g', 15) + ";";
						text += QString("%L1").arg(val.z, 0, 'g', 15) + ";";
						text += QString("%L1").arg(val.w, 0, 'g', 15);
					}
					else if (parameterList[i].varType == parameterContainer::typeRgb)
					{
						sRGB val = frames->GetFrame(f).parameters.Get<sRGB>(
							parameterList[i].containerName + "_" + parameterList[i].parameterName);
						text += QString::number(val.R) + ";";
						text += QString::number(val.G) + ";";
						text += QString::number(val.B);
					}
					else
					{
						text += EncodeText(frames->GetFrame(f).parameters.Get<QString>(
							parameterList[i].containerName + "_" + parameterList[i].parameterName));
					}
				}
				if (i != parameterList.size() - 1)
				{
					text += ";";
				}
			}
			text += "\n";
		}

		// Append interpolation types row for keyframe animations
		if (headerText == "keyframes")
		{
			text += "interpolation;";
			for (int i = 0; i < parameterList.size(); ++i)
			{
				switch (parameterList[i].morphType)
				{
					case morphNone: text += "morphNone"; break;
					case morphLinear: text += "morphLinear"; break;
					case morphLinearAngle: text += "morphLinearAngle"; break;
					case morphCatMullRom: text += "morphCatMullRom"; break;
					case morphCatMullRomAngle: text += "morphCatMullRomAngle"; break;
					case morphAkima: text += "morphAkima"; break;
					case morphAkimaAngle: text += "morphAkimaAngle"; break;
					case morphCubic: text += "morphCubic"; break;
					case morphCubicAngle: text += "morphCubicAngle"; break;
					case morphSteffen: text += "morphSteffen"; break;
					case morphSteffenAngle: text += "morphSteffenAngle"; break;
				}
				if (i != parameterList.size() - 1)
				{
					text += ";";
				}
			}
			text += "\n";
		}
	}
}

/**
 * Add the author text from the preferences as a line of the description (issue #299).
 * %date% and %time% in authorText are replaced by the given date (yyyy-MM-dd) and time (hh:mm).
 * When the description already has a line made from the same author text (with any date and
 * time), that line is updated instead of adding a second one, so saving a file again only
 * refreshes the date. Otherwise the line is added at the end. An empty author text leaves the
 * description unchanged.
 */
QString cSettings::AddAuthorTextToDescription(
	const QString &description, const QString &authorText, const QDateTime &dateTime)
{
	if (authorText.trimmed().isEmpty()) return description;

	QString authorLine = authorText;
	authorLine.replace("%date%", dateTime.toString("yyyy-MM-dd"));
	authorLine.replace("%time%", dateTime.toString("hh:mm"));
	// a line like "[CC BY 4.0]" would be read back as the start of a new section
	QString section;
	if (CheckSection(authorLine, section)) authorLine += " ";

	// pattern of a line made earlier from the same author text
	const QRegularExpression tokens("%date%|%time%");
	QStringList fixedParts = authorText.split(tokens);
	for (QString &part : fixedParts)
		part = QRegularExpression::escape(part);
	const QRegularExpression earlierLine("^" + fixedParts.join("[0-9:-]*") + " ?$");

	QStringList lines = description.split('\n');
	for (QString &line : lines)
	{
		if (!line.isEmpty() && earlierLine.match(line).hasMatch())
		{
			line = authorLine;
			return lines.join('\n');
		}
	}

	if (description.isEmpty()) return authorLine;
	if (description.endsWith('\n')) return description + authorLine;
	return description + '\n' + authorLine;
}

/**
 * Generate the settings file header with version and format information.
 * The header is used to identify valid Mandelbulber settings files during loading.
 */
QString cSettings::CreateHeader() const
{
	QString header("# Mandelbulber settings file\n");
	header += "# version " + QString::number(appVersion, 'f', 2) + "\n";

	switch (format)
	{
		case formatFullText: header += "# all parameters\n"; break;
		case formatCondensedText:
		case formatNetRender: header += "# only modified parameters\n"; break;
		case formatAppSettings: header += "# application settings\n"; break;
	}
	return header;
}

/**
 * Serialize a single parameter into a settings line: "name value;[script]".
 * Respects format filtering (full, condensed, net render, app settings) and
 * selective parameter lists. Skips parameters that match none of the active filters.
 */
QString cSettings::CreateOneLine(std::shared_ptr<const cParameterContainer> par, QString name) const
{
	QString text;

	cOneParameter parameter = par->GetAsOneParameter(name);
	enumParameterType parType = parameter.GetParameterType();

	// Determine if this parameter should be included based on format and parameter type
	bool selNormal =
		(format == formatFullText || format == formatCondensedText) && parType == paramStandard;

	bool selNetRender =
		(format == formatNetRender) && (parType == paramStandard || parType == paramOnlyForNet);

	// Allow selected app settings to be included in standard settings files
	bool additinalAppSetting = false;
	if (parType == paramApp && !listOfAppSettings.isEmpty())
	{
		if (listOfAppSettings.contains(name)) additinalAppSetting = true;
	}
	bool selAppSettings = (format == formatAppSettings && parType == paramApp) || additinalAppSetting;

	if (selNormal || selNetRender || selAppSettings)
	{
		QString value;
		enumVarType type = parameter.GetValueType();

		// Only serialize non-default values (except in full/net formats or if a script is attached)
		if (!parameter.isDefaultValue() || format == formatFullText || format == formatNetRender
				|| parameter.HasScript())
		{
			if (type == typeBool)
			{
				bool bValue = parameter.Get<bool>(valueActual);
				value = bValue ? "true" : "false";
			}
			else
			{
				if (parameter.IsEnumeration())
				{
					value = parameter.GetValueByEnumeration();
				}
				else
				{
					value = parameter.Get<QString>(valueActual);
				}
			}

			// formula_code is compressed and base64-encoded to save space
			if (name == "formula_code")
			{
				value = CompressAndCode(value);
			}
			else if (type == typeString)
			{
				value = EncodeText(value);
			}

			QString script = EncodeText(parameter.GetScript());

			if (script.isEmpty())
			{
				text = QString("%1 %2;\n").arg(name).arg(value);
			}
			else
			{
				// in one step, otherwise the script replaces a %2 or %3 inside the value
				text = QString("%1 %2;%3;\n").arg(name, value, script);
			}
		}
	}
	return text;
}

/**
 * Compress text using zlib and encode to base64.
 * Used for formula_code to reduce settings file size.
 */
QString cSettings::CompressAndCode(const QString &text) const
{
	QByteArray blob = text.toUtf8();
	QByteArray compressedBlob = qCompress(blob, 9);
	return compressedBlob.toBase64();
}

/**
 * Decode base64 data and decompress using zlib.
 * Reverse operation of CompressAndCode.
 */
QString cSettings::DecodeAndDecompress(const QString &text) const
{
	QByteArray compressedBlob = QByteArray::fromBase64(text.toUtf8());
	QByteArray blob = qUncompress(compressedBlob);
	return QString(blob);
}

/**
 * Save the generated settings text to a file.
 * Returns true on success, false if the file cannot be opened.
 */
bool cSettings::SaveToFile(QString filename) const
{
	WriteLogString("Saving settings started", filename, 2);
	QFile qFile(filename);
	if (qFile.open(QIODevice::WriteOnly))
	{
		QTextStream outStream(&qFile);
		outStream << settingsText;
		outStream.flush();
		qFile.close();
		return true;
	}
	else
	{
		cErrorMessage::showMessage(
			QString("Settings file not saved!\n") + filename + "\n" + qFile.errorString(),
			cErrorMessage::errorMessage);
		return false;
	}
}

/**
 * Copy the generated settings text to the system clipboard.
 */
void cSettings::SaveToClipboard() const
{
	WriteLog("Save settings to clipboard", 2);
	QClipboard *clipboard = QApplication::clipboard();
	clipboard->setText(settingsText);
}

/**
 * Load settings text from a file and compute its hash.
 * Returns true on success, false if the file cannot be opened.
 */
bool cSettings::LoadFromFile(QString filename)
{
	settingsText.clear();
	textPrepared = false;
	WriteLogString("Loading settings started", filename, 2);
	QFile qFile(filename);
	if (qFile.open(QIODevice::ReadOnly))
	{
		QTextStream inStream(&qFile);
		settingsText.append(inStream.readAll());
		qFile.close();
		textPrepared = true;

		// Compute MD4 hash of loaded settings for thumbnail generation
		QCryptographicHash hashCrypt(QCryptographicHash::Md4);
		hashCrypt.addData(settingsText.toLocal8Bit());
		hash = hashCrypt.result();

		WriteLogString("Settings loaded", settingsText, 2);

		return true;
	}
	else
	{
		if (!quiet)
		{
			cErrorMessage::showMessage(
				QString("Settings file not loaded!\n") + filename + "\n" + qFile.errorString(),
				cErrorMessage::errorMessage);
		}
		return false;
	}
}

/**
 * Load settings from a QString and compute its hash.
 * Returns true on success.
 */
bool cSettings::LoadFromString(const QString &_settingsText)
{
	settingsText = _settingsText;
	textPrepared = true;

	QCryptographicHash hashCrypt(QCryptographicHash::Md4);
	hashCrypt.addData(settingsText.toLocal8Bit());
	hash = hashCrypt.result();
	return true;
}

/**
 * Load settings text from the system clipboard.
 * Returns true on success, false if clipboard is empty or unavailable.
 */
bool cSettings::LoadFromClipboard()
{
	WriteLog("Load settings from clipboard", 2);
	QClipboard *clipboard = QApplication::clipboard();
	return LoadFromString(clipboard->text());
}

/**
 * Parse the settings file header to extract version and format information.
 * Validates the file structure and updates the format member variable.
 * Throws QString on error (caught by caller).
 */
void cSettings::DecodeHeader(QStringList &separatedText)
{
	if (textPrepared)
	{
		try
		{
			int size = separatedText.size();
			if (size < 3) throw QObject::tr("It's not valid Mandelbulber settings file. No header");

			QString firstLine = separatedText[0];

			if (!firstLine.contains("Mandelbulber settings file"))
				throw QObject::tr("It's not valid Mandelbulber settings file. Wrong header");

			QString secondLine = separatedText[1];
			int versionPos = secondLine.lastIndexOf("version");

			if (versionPos < 0)
				throw QObject::tr(
					"It's not valid Mandelbulber settings file. No information about version of file");

			int numberPos = versionPos + QString("version").length();

			bool ok;
			fileVersion = secondLine.mid(numberPos).toDouble(&ok);

			if (!ok)
				throw QObject::tr("It's not valid Mandelbulber settings file. Wrong file version number");

			if (fileVersion > appVersion)
				throw QObject::tr("File was saved in newer version of Mandelbulber\nFile version: ")
					+ QString::number(fileVersion);

			// Determine format from the third header line
			QString thirdLine = separatedText[2];
			if (thirdLine.contains("all parameters"))
			{
				format = formatFullText;
			}
			else if (thirdLine.contains("only modified parameters"))
			{
				format = formatCondensedText;
			}
			else if (thirdLine.contains("application settings"))
			{
				format = formatAppSettings;
			}
			else
			{
				throw QObject::tr(
					"It's not valid Mandelbulber settings file. Format not specified in the header");
			}
		}
		catch (QString &error)
		{
			if (!quiet)
			{
				cErrorMessage::showMessage(error, cErrorMessage::errorMessage);
			}
			textPrepared = false;
			return;
		}
	}
}

/**
 * Parse settings text and populate the parameter containers.
 * Handles section-based parsing, legacy compatibility migrations, frame/keyframe decoding,
 * and audio file loading. Returns true on success.
 */
bool cSettings::Decode(std::shared_ptr<cParameterContainer> par,
	std::shared_ptr<cFractalContainer> fractPar, std::shared_ptr<cAnimationFrames> frames,
	std::shared_ptr<cKeyframes> keyframes)
{
	WriteLog(
		"cSettings::Decode(std::shared_ptr<cParameterContainer> par, "
		"std::shared_ptr<cFractalContainer> fractPar, cAnimationFrames "
		"*frames)",
		2);

	QString settingsTextTrimmed = settingsText.trimmed();

#if QT_VERSION < QT_VERSION_CHECK(5, 14, 0)
	QStringList separatedText =
		settingsTextTrimmed.split(QRegExp("\n|\r\n|\r"), QString::KeepEmptyParts);
#else
	QStringList separatedText =
		settingsTextTrimmed.split(QRegularExpression("\n|\r\n|\r"), Qt::KeepEmptyParts);
#endif

	DecodeHeader(separatedText);

	// Inject temporary legacy params for old settings files (< v2.35).
	// These allow DecodeOneLine to store values; MigrateToObjectsTree() will consume and delete them.
	if (fileVersion < 2.35)
	{
		cObjectsTreeMigrator::InjectTemporaryLegacyBooleanParams(par);
		cObjectsTreeMigrator::InjectTemporaryLegacyFractalParams(par);
		cObjectsTreeMigrator::InjectTemporaryLegacyFormulaTransformParams(fractPar);
		cObjectsTreeMigrator::InjectTemporaryLegacyFormulaMaterialIdParams(par);
	}

	int errorCount = 0;

	// reset the deferred animation decode state for this file
	pendingFramesLines.clear();
	pendingKeyframeLines.clear();
	legacyTrackRenames.clear();
	rejectedAnimColumns.clear();
	migrationJournal.clear();

	QString section;
	if (textPrepared)
	{
		// Reset all parameters to defaults if not doing selective loading. Application-settings
		// files (the startup .ini and the resolution presets) store only paramApp parameters,
		// so they must never touch the scene: resetting/wiping the dynamic groups (primitives,
		// materials, lights, object-tree nodes) would destroy the default scene that was just
		// built in main() (its default light and nodes) and is not restored by such a file.
		if (listOfParametersToProcess.isEmpty() && format != formatAppSettings)
		{
			par->ResetAllToDefault();
			if (fractPar)
			{
				for (int i = 0; i < fractPar->size(); i++)
					fractPar->at(i)->ResetAllToDefault();
			}
			DeleteAllPrimitiveParams(par);
			listOfLoadedPrimitives.clear();
			DeleteAllMaterialParams(par);
			DeleteAllLightParams(par);
			DeleteAllNodeParams(par);
			// Only initialize nodes that are actually defined in this .fract file.
			// Scanning the text prevents creating a phantom node_0001 when the file
			// only defines node_0002+ (which would duplicate the fractal with objectid=1).
			QSet<int> definedNodeIds;
			for (const QString &line : separatedText)
			{
				QString trimmed = line.trimmed();
				if (trimmed.startsWith("node_") && trimmed.contains("_definition"))
				{
					QStringList parts = trimmed.split('_');
					if (parts.size() >= 3)
					{
						bool ok = false;
						int nid = parts[1].toInt(&ok);
						if (ok && nid > 0) definedNodeIds.insert(nid);
					}
				}
			}
			if (definedNodeIds.isEmpty())
			{
				InitNodeParams(1, par);
			}
			else
			{
				for (int nid : definedNodeIds)
					InitNodeParams(nid, par);
			}

			if (frames)
			{
				frames->ClearAll();
				frames->RemoveAllAudioParameters(par);
			}
			if (keyframes)
			{
				keyframes->ClearAll();
				keyframes->ClearMorphCache();
				keyframes->RemoveAllAudioParameters(par);
			}
		}

		// Parse each line, dispatching to the appropriate handler based on section
		for (int l = 3; l < separatedText.size(); l++)
		{
			QString line = separatedText[l];
			bool isNewSection = CheckSection(line, section);

			if (isNewSection)
			{
				continue;
			}
			else if (section == QString("description"))
			{
				// Concatenate multi-line description
				QString description = "";
				if (par->IfExists("description")) description = par->Get<QString>("description");
				if (description != "") description += "\n";
				description += line;
				par->Set("description", description);
				continue;
			}
			else
			{
				if (line == "") continue;
				bool result = false;

				if (section == QString("main_parameters"))
				{
					QString decodeLine = line.trimmed();
					bool decodedAsLegacyFractalParam = false;

					// Try to resolve legacy fractal parameters (old format: param_index)
					if (fileVersion < 2.35 && fractPar && !decodeLine.isEmpty())
					{
						std::shared_ptr<cParameterContainer> targetContainer;
						QString resolvedLine;
						if (cObjectsTreeMigrator::TryResolveLegacyFractalParam(
									decodeLine, par, fractPar, resolvedLine, targetContainer))
						{
							decodeLine = resolvedLine;
							result = DecodeOneLine(targetContainer, decodeLine);
							decodedAsLegacyFractalParam = true;
						}
					}

					// Apply selective loading filter for main parameters
					if (!decodedAsLegacyFractalParam && !listOfParametersToProcess.isEmpty())
					{
						int firstSpace = decodeLine.indexOf(' ');
						QString parameterName = decodeLine.left(firstSpace);

						// Override fractal index if forced
						if (forcedFractalFormulaIndex > 0)
						{
							bool conversionOK = false;
							parameterName.right(1).toInt(&conversionOK);
							if (conversionOK)
							{
								QString digit = QString::number(forcedFractalFormulaIndex);
								decodeLine[firstSpace - 1] = digit[0];
								parameterName[firstSpace - 1] = digit[0];
							}
						}

						if (!listOfParametersToProcess.contains(QString("main_") + parameterName)) continue;
					}

					if (!decodedAsLegacyFractalParam) result = DecodeOneLine(par, decodeLine);
				}
				else if (section.contains("fractal"))
				{
					// Section names: "fractal_1", "fractal_2", ... (1-based in file, 0-based internally)
					int fractalIndex = section.mid(8).toInt() - 1;
					if (forcedFractalFormulaIndex > 0) fractalIndex = forcedFractalFormulaIndex - 1;

					if (!listOfParametersToProcess.isEmpty())
					{
						int firstSpace = line.indexOf(' ');
						QString parameterName = line.left(firstSpace);
						if (forcedFractalFormulaIndex == -1
								&& !listOfParametersToProcess.contains(
									QString("fractal%1_").arg(fractalIndex) + parameterName))
							continue;
					}

					if (fractPar)
					{
						fractPar->ensureCapacity(fractalIndex);
						result = DecodeOneLine(fractPar->at(fractalIndex), line);
					}
				}
				else if (section == QString("frames"))
				{
					// Variant C2: buffer the raw section lines; decoding happens after
					// Compatibility2() so columns can be mapped onto migrated parameters.
					if (listOfParametersToProcess.isEmpty() && frames)
					{
						sPendingAnimLine pl;
						pl.fileLine = l;
						pl.text = line;
						pendingFramesLines.append(pl);
					}
					result = true;
				}
				else if (section == QString("keyframes"))
				{
					if (listOfParametersToProcess.isEmpty() && keyframes)
					{
						sPendingAnimLine pl;
						pl.fileLine = l;
						pl.text = line;
						pendingKeyframeLines.append(pl);
					}
					result = true;
				}

				if (!result)
				{
					if (!quiet)
					{
						QString errorMessage = QObject::tr("Error in settings file. Line: ")
																	 + QString::number(l) + " (" + line + ")";
						cErrorMessage::showMessage(errorMessage, cErrorMessage::errorMessage);
					}
					errorCount++;
					if (errorCount > 3)
					{
						if (!quiet)
						{
							cErrorMessage::showMessage(
								QObject::tr("Too many errors in settings file"), cErrorMessage::errorMessage);
						}
						return false;
					}
				}
			}
		}

		// Ensure at least one material is defined
		if (format != formatAppSettings)
		{
			CheckIfMaterialsAreDefined(par);
		}

		// Apply version-specific compatibility migrations FIRST (variant C2): after this the
		// containers hold the live 2.35 parameters and the migration journal is available.
		if (format != formatAppSettings)
		{
			Compatibility2(par, fractPar);
		}

		// Decode the buffered animation sections now that the tree exists: legacy columns
		// are mapped onto their migrated destinations (journal), values are converted and
		// tracks are registered under their final names.
		if (listOfParametersToProcess.isEmpty())
		{
			if (!pendingFramesLines.isEmpty() && frames)
			{
				if (!DecodeAnimationSection(pendingFramesLines, par, fractPar, frames))
				{
					if (!quiet)
					{
						cErrorMessage::showMessage(
							QObject::tr("Too many errors in settings file"), cErrorMessage::errorMessage);
					}
					return false;
				}
			}
			if (!pendingKeyframeLines.isEmpty() && keyframes)
			{
				if (!DecodeAnimationSection(pendingKeyframeLines, par, fractPar, keyframes))
				{
					if (!quiet)
					{
						cErrorMessage::showMessage(
							QObject::tr("Too many errors in settings file"), cErrorMessage::errorMessage);
					}
					return false;
				}
			}
		}

		// Defensive post-pass for pre-2.25 light rotation tracks. With the C2 mapping the
		// alpha/beta columns are already fanned into main_light1_rotation during the section
		// decode (decision for F4.9), so this normally finds nothing to do; it still covers
		// containers filled by other paths (netrender, queue re-loads).
		if (format != formatAppSettings)
		{
			Compatibility3(keyframes, par, fractPar);
		}

		// Add default camera animation parameters if keyframes exist but are empty
		if (keyframes && listOfParametersToProcess.isEmpty())
		{
			if (keyframes->GetListOfUsedParameters().size() == 0)
			{
				keyframes->AddAnimatedParameter("camera", par->GetAsOneParameter("camera"), par);
				keyframes->AddAnimatedParameter("target", par->GetAsOneParameter("target"), par);
				keyframes->AddAnimatedParameter("camera_top", par->GetAsOneParameter("camera_top"), par);
			}
		}

		// Process audio-linked parameters after animation data is loaded. Their keys embed
		// the full track names, so pre-migration names are rewritten with the track map
		// collected by the section decode (fan-out duplicates the entry per destination).
		if (listOfParametersToProcess.isEmpty())
		{
			if (keyframes && linesWithSoundParameters.length() > 0)
			{
				foundAnimSoundParameters = true;
				for (const auto &linesWithSoundParameter : linesWithSoundParameters)
				{
					QStringList rewritten = rewriteAnimSoundLine(linesWithSoundParameter);
					for (const QString &oneRewritten : rewritten)
					{
						if (fileVersion < 2.35)
						{
							// skip keys of dropped/unmapped tracks (their parameters were
							// never registered, so decoding them would only raise errors)
							const QString keyName = oneRewritten.trimmed().section(' ', 0, 0);
							if (!par->IfExists(keyName))
							{
								WriteLog(
									QObject::tr("Animation import: dropped audio-modulation key ") + keyName, 2);
								continue;
							}
						}
						bool result = DecodeOneLine(par, oneRewritten);
						if (!result)
						{
							if (!quiet)
							{
								QString errorMessage = QObject::tr("Error in settings file. Line: ") + oneRewritten;
								cErrorMessage::showMessage(errorMessage, cErrorMessage::errorMessage);
							}
							errorCount++;
							if (errorCount > 3)
							{
								if (!quiet)
								{
									cErrorMessage::showMessage(
										QObject::tr("Too many errors in settings file"), cErrorMessage::errorMessage);
								}
								return false;
							}
						}
					}
				}
			}
		}

		// Load audio files referenced by animation/keyframe data
		if (listOfParametersToProcess.isEmpty())
		{
			if (frames) frames->LoadAllAudioFiles(par, !quiet);
			if (keyframes) keyframes->LoadAllAudioFiles(par, !quiet);
		}

		return true;
	}
	else
	{
		return false;
	}
}

/**
 * Check if any material parameters are defined. If none are found, initialize material 1.
 * Returns true if materials were already defined, false if a new one was initialized.
 */
bool cSettings::CheckIfMaterialsAreDefined(std::shared_ptr<cParameterContainer> par)
{
	bool matParameterFound = false;
	QList<QString> list = par->GetListOfParameters();
	for (auto parameterName : list)
	{
		if (parameterName.left(3) == "mat")
		{
			matParameterFound = true;
			break;
		}
	}

	// If formula_material_id references material 1 but it is not defined, mark as not found
	if (par->IfExists("formula_material_id"))
	{
		if (par->Get<int>("formula_material_id") == 1 && !par->IfExists("mat1_is_defined"))
		{
			matParameterFound = false;
		}
	}

	if (!matParameterFound)
	{
		InitMaterialParams(1, par);
		par->Set("mat1_is_defined", true);
	}
	return matParameterFound;
}

/**
 * Parse a single settings line and set the corresponding parameter value.
 * Handles parameter name/value extraction, quote stripping, compatibility transformations,
 * lazy initialization of primitives/materials/lights/nodes, and script attachment.
 * Returns true on success, false on error.
 */
bool cSettings::DecodeOneLine(std::shared_ptr<cParameterContainer> par, QString line)
{
	line = line.trimmed();
	if (line.isEmpty()) return true;

	int firstSpace = line.indexOf(' ');
	int semicolon = line.indexOf(';');
	if (firstSpace < 0 || semicolon < 0 || semicolon <= firstSpace) return false;

	QString parameterName = line.left(firstSpace).trimmed();
	QString value = line.mid(firstSpace + 1, semicolon - firstSpace - 1).trimmed();
	QString script;

	// Strip enclosing quotes from parameter name and value
	auto stripEnclosingQuotes = [](const QString &text) -> QString
	{
		if (text.size() >= 2)
		{
			const QChar first = text.at(0);
			const QChar last = text.at(text.size() - 1);
			if ((first == '"' && last == '"') || (first == '\'' && last == '\''))
			{
				return text.mid(1, text.size() - 2).trimmed();
			}
		}
		return text;
	};
	parameterName = stripEnclosingQuotes(parameterName);
	value = stripEnclosingQuotes(value);

	// Extract optional script portion (after the second semicolon)
	if (semicolon < line.length() - 2)
	{
		int semicolon2 = line.indexOf(';', semicolon + 1);
		script = DecodeText(line.mid(semicolon + 1, semicolon2 - semicolon - 1));
	}
	value = DecodeText(value);

	// Apply version-specific name/value transformations
	Compatibility(parameterName, value);

	// Skip parameter if compatibility handler marked it for skipping
	if (parameterName == "skip") return true;

	// Lazy-initialize primitive parameters if this is a new primitive parameter
	if (parameterName.left(parameterName.indexOf('_')) == "primitive")
	{
		QStringList split = parameterName.split('_');
		if (split.size() >= 3)
		{
			QString primitiveName = split.at(0) + "_" + split.at(1) + "_" + split.at(2);
			// Initialize only when the primitive is not yet known to the container. An unknown
			// parameter of an already initialized primitive (typo or parameter removed in newer
			// versions) must not run InitPrimitiveParams() again, otherwise every existing
			// parameter of that primitive is reported as duplicated.
			if (!par->IfExists(primitiveName + "_enabled"))
			{
				int primitiveIndex = split.at(2).toInt();
				fractal::enumObjectType objectType = cPrimitives::PrimitiveNameToEnum(split.at(1));
				sPrimitiveItem item(objectType, primitiveIndex, primitiveName, split.at(1));
				InitPrimitiveParams(item, par);
				if (!listOfLoadedPrimitives.contains(primitiveName))
					listOfLoadedPrimitives.append(primitiveName);

				// Inject temporary legacy transform params for old settings files (< v2.35).
				// MigrateToObjectsTree() will migrate them to node-based params and delete them.
				if (fileVersion < 2.35)
				{
					cObjectsTreeMigrator::InjectTemporaryLegacyPrimitiveTransformParams(par, primitiveIndex);
					// Inject temporary legacy node params needed during decode for migration.
					// MigrateToObjectsTree() will migrate them to node-based params and delete them.
					cObjectsTreeMigrator::InjectTemporaryLegacyPrimitiveNodeParams(par, primitiveName);
				}
			}
		}
	}

	// Lazy-initialize material parameters if this is a new material parameter
	if (parameterName.left(3) == "mat")
	{
		if (!par->IfExists(parameterName))
		{
			int positionOfDash = parameterName.indexOf('_');
			int matIndex = parameterName.mid(3, positionOfDash - 3).toInt();
			QString shortName = parameterName.mid(positionOfDash + 1);
			if (cMaterial::paramsList.indexOf(shortName) >= 0)
			{
				InitMaterialParams(matIndex, par);
				PreCompatibilityMaterials(matIndex, par);
				par->Set(QString("mat%1_is_defined").arg(matIndex), true);
			}
			else
			{
				if (!quiet)
				{
					cErrorMessage::showMessage(
						QObject::tr("Unknown parameter: ") + parameterName, cErrorMessage::errorMessage);
				}
				return false;
			}
		}
	}

	// Lazy-initialize light parameters if this is a new light parameter
	if (parameterName.left(5) == "light")
	{
		if (!par->IfExists(parameterName))
		{
			int positionOfDash = parameterName.indexOf('_');
			int lightIndex = parameterName.mid(5, positionOfDash - 5).toInt();
			QString shortName = parameterName.mid(positionOfDash + 1);
			if (cLight::paramsList.indexOf(shortName) >= 0)
			{
				InitLightParams(lightIndex, par);
				par->Set(QString("light%1_is_defined").arg(lightIndex), true);
			}
			else
			{
				if (!quiet)
				{
					cErrorMessage::showMessage(
						QObject::tr("Unknown parameter: ") + parameterName, cErrorMessage::errorMessage);
				}
				return false;
			}
		}
	}

	// Lazy-initialize node parameters if this is a new node parameter
	if (parameterName.left(5) == "node_")
	{
		if (!par->IfExists(parameterName))
		{
			QStringList split = parameterName.split('_');
			if (split.size() >= 3)
			{
				bool conversionOK = false;
				int nodeId = split.at(1).toInt(&conversionOK);
				if (conversionOK && nodeId > 0)
				{
					static const QStringList validNodeParams = {"definition", "position", "rotation", "scale",
						"repeat", "material", "enabled", "detail_level_multiplier", "julia_mode", "julia_c",
						"fractal_constant_factor", "initial_waxis", "smooth_de_combine_enable",
						"smooth_de_combine_distance", "smooth_de_combine_type", "smooth_de_combine_weight",
						"formula_maxiter", "formula_stop_iteration"};
					QString shortName = split.mid(2).join('_');
					if (validNodeParams.contains(shortName))
					{
						InitNodeParams(nodeId, par);
					}
					else
					{
						if (!quiet)
						{
							cErrorMessage::showMessage(
								QObject::tr("Unknown parameter: ") + parameterName, cErrorMessage::errorMessage);
						}
						return false;
					}
				}
			}
		}
	}

	// Defer audio-linked parameter processing until after animation data is loaded
	if (parameterName.left(9) == "animsound")
	{
		if (!foundAnimSoundParameters)
		{
			linesWithSoundParameters.append(line);
			return true;
		}
	}

	// Ignore flight animation audio parameters
	if (parameterName.left(15) == "flightanimsound")
	{
		return true;
	}

	// Ignore temporary legacy parameters leaked into settings files by the development builds
	// of the objects-tree migration (before v2.35). Those names were injected by
	// InjectTemporaryLegacy*Params() while reading old files and some of them were not removed
	// afterwards, so they got saved into .fract files and into the settings text sent to
	// NetRender clients. They are not valid parameters in files declaring v2.35 or newer, and
	// counting them as decoding errors would abort the whole load (the [keyframes] section is
	// stored at the end of the text, so it would be silently dropped).
	if (cObjectsTreeMigrator::IsTemporaryLegacyParamName(parameterName)
			&& !par->IfExists(parameterName))
		return true;

	// Validate parameter type and set value
	enumVarType varType = par->GetVarType(parameterName);

	if (varType == typeNull)
	{
		if (!quiet)
		{
			cErrorMessage::showMessage(
				QObject::tr("Unknown parameter: ") + parameterName, cErrorMessage::errorMessage);
		}
		return false;
	}
	else
	{
		if (varType != typeString)
		{
			if (value.size() == 0)
			{
				if (!quiet)
				{
					cErrorMessage::showMessage(
						QObject::tr("Missing value for parameter %1").arg(parameterName),
						cErrorMessage::errorMessage);
				}
				return false;
			}
		}
		if (varType == typeBool)
		{
			value = value == QString("true") ? "1" : "0";
		}
		else if (varType == typeDouble || varType == typeVector3 || varType == typeVector4)
		{
			value = everyLocaleDouble(value);
		}

		// Decompress formula_code if needed
		if (parameterName == "formula_code")
		{
			value = DecodeAndDecompress(value);
		}

		// Convert enumeration string to index
		if (par->GetAsOneParameter(parameterName).IsEnumeration())
		{
			par->Set(parameterName, par->GetAsOneParameter(parameterName).GetIndexByEnumeration(value));
		}
		else
		{
			par->Set(parameterName, value);
		}

		if (!script.isEmpty()) par->SetScript(parameterName, script);

		return true;
	}
}

/**
 * Detect if a line is a section header (e.g. "[main_parameters]").
 * Updates section with the section name and returns true if detected.
 */
bool cSettings::CheckSection(QString text, QString &section)
{
	if (text.left(1) == "[" && text.right(1) == "]")
	{
		section = text.mid(1, text.length() - 2);
		return true;
	}
	return false;
}

/**
 * Resolves the destinations of one legacy animation column by composing the migration
 * journal moves transitively: a journal target can itself be a journal source (for
 * example main_fractal_position fans out onto fractalK_formula_position, which the
 * objects-tree pass then moves onto the node parameters). The visited set and the work
 * guard terminate on cycles; an explicit "no target" record marks the name as known and
 * dropped (the caller then reports it in the summary warning).
 */
QList<sAnimTarget> cSettings::resolveLegacyAnimTargets(
	const QString &container, const QString &param, bool &known) const
{
	QList<sAnimTarget> out;
	known = false;

	QList<QPair<QString, QString>> queue;
	queue.append(qMakePair(container, param));
	QSet<QString> visited;
	int guard = 0;

	while (!queue.isEmpty() && guard++ < 128)
	{
		const QPair<QString, QString> cur = queue.takeFirst();
		const QString key = cur.first + "|" + cur.second;
		if (visited.contains(key))
		{
			continue;
		}
		visited.insert(key);

		for (const sParamMove &move : migrationJournal)
		{
			if (move.oldContainerName == cur.first && move.oldParameterName == cur.second)
			{
				known = true;
				if (move.targets.isEmpty())
				{
					// explicitly dropped by the migration
					return QList<sAnimTarget>();
				}
				for (const sAnimTarget &t : move.targets)
				{
					// a self-mapping record (fov->fov with a converter) is terminal: its target
					// equals the record key and must not be treated as an intermediate hop
					bool intermediate = !(t.containerName == cur.first && t.parameterName == cur.second);
					if (intermediate)
					{
						for (const sParamMove &m2 : migrationJournal)
						{
							if (m2.oldContainerName == t.containerName && m2.oldParameterName == t.parameterName)
							{
								intermediate = true;
								break;
							}
							intermediate = false;
						}
					}
					if (intermediate)
					{
						queue.append(qMakePair(t.containerName, t.parameterName));
					}
					else
					{
						out.append(t);
					}
				}
				break;
			}
		}
	}

	// deduplicate while preserving order
	QList<sAnimTarget> result;
	for (const sAnimTarget &t : out)
	{
		bool dup = false;
		for (const sAnimTarget &u : result)
		{
			if (u.containerName == t.containerName && u.parameterName == t.parameterName
					&& u.valueConv == t.valueConv)
			{
				dup = true;
				break;
			}
		}
		if (!dup)
		{
			result.append(t);
		}
	}
	return result;
}

/**
 * Decodes one buffered animation section ([frames] or [keyframes]) AFTER the containers
 * were migrated (variant C2, checklist F4). The header columns are mapped through the
 * migration journal (with the name-level Compatibility() renames as fallback), the
 * destination tracks are registered under their final live names, and every data cell is
 * converted with the shared legacy value converters before being stored. Returns false
 * only for structural format errors; unresolvable pre-2.35 columns are collected into
 * rejectedAnimColumns for the summary warning (decision D-006).
 */
bool cSettings::DecodeAnimationSection(const QList<sPendingAnimLine> &lines,
	std::shared_ptr<cParameterContainer> par, std::shared_ptr<cFractalContainer> fractPar,
	std::shared_ptr<cAnimationFrames> frames)
{
	if (lines.isEmpty() || !frames)
	{
		return true;
	}

	const QStringList header = lines.first().text.split(';');
	if (header.isEmpty() || header[0].trimmed() != QString("frame"))
	{
		if (!quiet)
		{
			cErrorMessage::showMessage(
				QObject::tr("Missing column 'frame' in the list of animation frames"),
				cErrorMessage::errorMessage);
		}
		return false;
	}
	int firstParamCol = 1;
	if (fileVersion >= 2.26)
	{
		if (header.size() < 2 || header[1].trimmed() != QString("framesPerKeyframe"))
		{
			if (!quiet)
			{
				cErrorMessage::showMessage(
					QObject::tr("Missing column 'framesPerKeyframe' in the list of animation frames"),
					cErrorMessage::errorMessage);
			}
			return false;
		}
		firstParamCol = 2;
	}

	// ------------------------------------------------------------------
	// 1. parse the header into column groups (merge _x/_y/_z[_w], _R/_G/_B)
	// ------------------------------------------------------------------
	QList<sAnimColGroup> groups;
	for (int i = firstParamCol; i < header.size(); ++i)
	{
		sAnimColGroup g;
		g.firstCol = i;
		const QString col = header[i].trimmed();
		bool merged = false;

		if (col.length() > 2)
		{
			const QString suff = col.right(2);
			if (suff == QString("_x") && i + 2 < header.size()
					&& header[i + 1].trimmed().right(2) == QString("_y")
					&& header[i + 2].trimmed().right(2) == QString("_z"))
			{
				g.srcType = parameterContainer::typeVector3;
				g.colCount = 3;
				if (i + 3 < header.size() && header[i + 3].trimmed().right(2) == QString("_w"))
				{
					g.srcType = parameterContainer::typeVector4;
					g.colCount = 4;
				}
				g.oldFull = col.left(col.size() - 2);
				merged = true;
			}
			else if (suff == QString("_R") && i + 2 < header.size()
							 && header[i + 1].trimmed().right(2) == QString("_G")
							 && header[i + 2].trimmed().right(2) == QString("_B"))
			{
				g.srcType = parameterContainer::typeRgb;
				g.colCount = 3;
				g.oldFull = col.left(col.size() - 2);
				merged = true;
			}

			if (merged)
			{
				// keep the old guard: when a literal "name_x" parameter exists in the
				// container, the columns are independent scalars and must NOT be merged
				const int fu = g.oldFull.indexOf('_');
				if (fu > 0)
				{
					const QString cn = g.oldFull.left(fu);
					std::shared_ptr<cParameterContainer> cont =
						cAnimationFrames::ContainerSelector(cn, par, fractPar);
					if (cont && cont->IfExists(col))
					{
						g.srcType = parameterContainer::typeNull;
						g.colCount = 1;
						g.oldFull = col;
						merged = false;
					}
				}
			}
		}
		if (g.oldFull.isEmpty())
		{
			g.oldFull = col;
			g.srcType = parameterContainer::typeNull;
			g.colCount = 1;
			merged = false;
		}
		i += g.colCount - 1;
		groups.append(g);
	}

	// ------------------------------------------------------------------
	// 2. resolve destinations per group: journal, then Compatibility rename
	// ------------------------------------------------------------------
	for (sAnimColGroup &g : groups)
	{
		const int fu = g.oldFull.indexOf('_');
		QString container = fu > 0 ? g.oldFull.left(fu) : QString("main");
		QString param = fu > 0 ? g.oldFull.mid(fu + 1) : g.oldFull;

		bool known = false;
		QList<sAnimTarget> targets;
		if (fileVersion < 2.35)
		{
			targets = resolveLegacyAnimTargets(container, param, known);
		}

		if (targets.isEmpty() && !known)
		{
			// name-level rename pass (also the identity path for files >= 2.35)
			QString newName = param;
			QString dummy;
			Compatibility(newName, dummy);
			if (newName == QString("skip"))
			{
				// intentionally dropped by Compatibility (e.g. pre-2.19 palette extras)
				known = true;
			}
			else
			{
				targets.append(sAnimTarget(container, newName));
			}
		}

		for (const sAnimTarget &t : targets)
		{
			sAnimDst dst;
			dst.target = t;
			g.dsts.append(dst);
		}
	}

	// ------------------------------------------------------------------
	// 3. light alpha/beta fan-in onto main_light1_rotation (F4.9 option b)
	// ------------------------------------------------------------------
	if (fileVersion < 2.25)
	{
		int alphaGi = -1;
		int betaGi = -1;
		for (int gi = 0; gi < groups.size(); ++gi)
		{
			for (const sAnimDst &dst : groups[gi].dsts)
			{
				if (dst.target.containerName != QString("main")
						|| groups[gi].srcType != parameterContainer::typeNull)
				{
					continue;
				}
				if (dst.target.parameterName == QString("light1_alpha") && alphaGi < 0)
				{
					alphaGi = gi;
				}
				else if (dst.target.parameterName == QString("light1_beta") && betaGi < 0)
				{
					betaGi = gi;
				}
			}
		}
		if (alphaGi >= 0 && betaGi >= 0)
		{
			sAnimDst dst;
			dst.target = sAnimTarget("main", "light1_rotation");
			groups[alphaGi].dsts.clear();
			groups[alphaGi].dsts.append(dst);
			groups[alphaGi].fanInRole = 1;
			groups[alphaGi].fanInPartner = betaGi;
			groups[betaGi].dsts.clear();
			groups[betaGi].fanInRole = 2; // its cells are consumed by the alpha group
		}
	}

	// ------------------------------------------------------------------
	// 4. destination-claim conflicts: concrete (single-target) columns win
	//    over fan-out columns; ties are resolved last-column-wins (F4.7)
	// ------------------------------------------------------------------
	{
		QHash<QString, QList<QPair<int, int>>> claims; // destination full -> [(group,dst)]
		for (int gi = 0; gi < groups.size(); ++gi)
		{
			for (int di = 0; di < groups[gi].dsts.size(); ++di)
			{
				const sAnimTarget &t = groups[gi].dsts[di].target;
				claims[t.containerName + "_" + t.parameterName].append(qMakePair(gi, di));
			}
		}
		QSet<QString> toRemove;
		for (auto it = claims.constBegin(); it != claims.constEnd(); ++it)
		{
			const QList<QPair<int, int>> &cs = it.value();
			if (cs.size() < 2)
			{
				continue;
			}
			int winGi = cs.first().first;
			for (int j = 1; j < cs.size(); ++j)
			{
				const int gi2 = cs[j].first;
				const int size2 = groups[gi2].dsts.size();
				const int sizeWin = groups[winGi].dsts.size();
				if (size2 < sizeWin || (size2 == sizeWin && gi2 > winGi))
				{
					winGi = gi2;
				}
			}
			for (const QPair<int, int> &c : cs)
			{
				if (c.first != winGi)
				{
					toRemove.insert(QString("%1:%2").arg(c.first).arg(c.second));
				}
			}
			if (winGi != cs.first().first || cs.size() > 1)
			{
				WriteLog(QObject::tr("Animation import: column conflicts for destination ") + it.key(), 2);
			}
		}
		for (int gi = 0; gi < groups.size(); ++gi)
		{
			sAnimColGroup &g = groups[gi];
			for (int di = g.dsts.size() - 1; di >= 0; --di)
			{
				if (toRemove.contains(QString("%1:%2").arg(gi).arg(di)))
				{
					g.dsts.removeAt(di);
				}
			}
		}
	}

	// ------------------------------------------------------------------
	// 5. register the destination tracks under their final names
	// ------------------------------------------------------------------
	for (int gi = 0; gi < groups.size(); ++gi)
	{
		sAnimColGroup &g = groups[gi];
		int di = 0;
		while (di < g.dsts.size())
		{
			const sAnimTarget &t = g.dsts[di].target;
			const QString full = t.containerName + "_" + t.parameterName;
			// check the destination directly: AddAnimatedParameter() logs its own warnings
			// for unknown parameters, which would flood the log with rejected legacy columns
			std::shared_ptr<cParameterContainer> destCont =
				cAnimationFrames::ContainerSelector(t.containerName, par, fractPar);
			bool registrable = destCont && destCont->IfExists(t.parameterName)
												 && !destCont->GetAsOneParameter(t.parameterName).IsEmpty();
			if (!registrable || !frames->AddAnimatedParameter(full, par, fractPar))
			{
				rejectedAnimColumns.append(g.oldFull + QString(" -> ") + full);
				if (fileVersion >= 2.35)
				{
					// native files must stay internally consistent: hard error (F4.12)
					if (!quiet)
					{
						cErrorMessage::showMessage(
							QObject::tr("Unknown parameter in animation frames: ") + full,
							cErrorMessage::errorMessage);
					}
					return false;
				}
				g.dsts.removeAt(di);
				continue;
			}
			const int idx = frames->IndexOnList(t.parameterName, t.containerName);
			if (idx >= 0)
			{
				g.dsts[di].trackIndex = idx;
				g.dsts[di].varType = frames->GetListOfParameters().at(idx).varType;
			}
			legacyTrackRenames.insert(g.oldFull, full);
			++di;
		}
		if (g.dsts.isEmpty() && g.fanInRole == 0)
		{
			if (!g.rejected)
			{
				g.rejected = true;
				if (!rejectedAnimColumns.contains(g.oldFull))
				{
					rejectedAnimColumns.append(g.oldFull);
				}
			}
		}
	}

	// ------------------------------------------------------------------
	// 6. data rows: convert cells, write the live containers, snapshot frames
	// ------------------------------------------------------------------
	std::shared_ptr<cParameterContainer> parSaved(new cParameterContainer());
	*parSaved = *par;
	std::shared_ptr<cFractalContainer> fractSaved(new cFractalContainer());
	*fractSaved = *fractPar;

	const int expectedCols = header.size();
	QString interpolationLine;
	bool rowError = false;

	for (int li = 1; li < lines.size() && !rowError; ++li)
	{
		const QString rawLine = lines[li].text;
		if (rawLine.trimmed().isEmpty())
		{
			continue;
		}
		const QStringList cells = rawLine.split(';');
		if (cells[0] == QString("interpolation"))
		{
			interpolationLine = rawLine;
			continue;
		}
		if (cells.size() != expectedCols)
		{
			if (!quiet)
			{
				cErrorMessage::showMessage(
					QObject::tr("Wrong number of columns"), cErrorMessage::errorMessage);
			}
			rowError = true;
			break;
		}

		const int frameCount = cells[0].toInt();
		int numberOfSubFrames = 0;
		if (fileVersion >= 2.26)
		{
			numberOfSubFrames = cells[1].toInt();
		}
		else
		{
			numberOfSubFrames = parSaved->Get<int>("frames_per_keyframe");
		}
		if (frameCount != frames->GetNumberOfFrames())
		{
			if (!quiet)
			{
				cErrorMessage::showMessage(
					QObject::tr("Missing frame no ") + QString::number(frames->GetNumberOfFrames()),
					cErrorMessage::errorMessage);
			}
			rowError = true;
			break;
		}

		// numeric cell value helper (mirrors the old DecodeFramesLine parsing)
		auto cellDouble = [&](int col) -> double
		{
			// guard against malformed short rows: never read past the vector
			if (col >= cells.size()) return 0.0;
			return systemData.locale.toDouble(everyLocaleDouble(cells[col]));
		};

		QHash<QString, double> rowValues;

		// two passes: pass 0 writes the independent converters, pass 1 the ones whose
		// context depends on other cells of the same row (D-011)
		for (int pass = 0; pass < 2; ++pass)
		{
			for (int gi = 0; gi < groups.size(); ++gi)
			{
				const sAnimColGroup &g = groups[gi];
				if (g.fanInRole == 2)
				{
					continue; // consumed by the alpha partner group
				}
				for (const sAnimDst &dst : g.dsts)
				{
					const bool dependent = dst.target.valueConv == eAnimValueConv::volumetricVisibilityRenorm
																 || dst.target.valueConv == eAnimValueConv::waterRelativeAmplitude;
					if ((pass == 1) != dependent)
					{
						continue;
					}

					const sAnimTarget &t = dst.target;
					std::shared_ptr<cParameterContainer> cont =
						cAnimationFrames::ContainerSelector(t.containerName, par, fractPar);
					if (!cont)
					{
						continue;
					}
					const QString pname = t.parameterName;
					const QString full = t.containerName + "_" + pname;

					if (g.fanInRole == 1)
					{
						// light rotation from the alpha/beta scalar columns (empty -> 0,
						// same semantics as the old Compatibility3)
						const sAnimColGroup &bg = groups[g.fanInPartner];
						const double a = cells[g.firstCol].isEmpty() ? 0.0 : cellDouble(g.firstCol);
						const double b = cells[bg.firstCol].isEmpty() ? 0.0 : cellDouble(bg.firstCol);
						cont->Set(pname, CVector3(a, b, 0.0));
						continue;
					}

					if (cells[g.firstCol].isEmpty())
					{
						cont->SetEmpty(pname);
						continue;
					}

					if (t.valueConv == eAnimValueConv::vector3ToScalarX)
					{
						// merged _x/_y/_z group collapses onto the scalar .x (decision D-008)
						const double v = cellDouble(g.firstCol);
						cont->Set(pname, v);
						rowValues.insert(full, v);
						continue;
					}

					switch (dst.varType)
					{
						case parameterContainer::typeVector3:
						{
							if (g.srcType == parameterContainer::typeNull)
							{
								// scalar source -> vector destination: the converter produced
								// a space-separated tuple (constantFactorScalarToTriplet);
								// reading component cells past the group would be out of range
								const QString conv =
									ApplyLegacyAnimValue(t.valueConv, cells[g.firstCol], t, *parSaved, rowValues);
								const QStringList parts = conv.split(' ', Qt::SkipEmptyParts);
								auto pd = [&](int k, double fallback) -> double
								{
									return k < parts.size()
													 ? systemData.locale.toDouble(everyLocaleDouble(parts.at(k)))
													 : fallback;
								};
								CVector3 v;
								v.x = pd(0, 0.0);
								v.y = pd(1, v.x);
								v.z = pd(2, v.x);
								cont->Set(pname, v);
								rowValues.insert(full, v.x);
								break;
							}
							CVector3 v(
								cellDouble(g.firstCol), cellDouble(g.firstCol + 1), cellDouble(g.firstCol + 2));
							cont->Set(pname, v);
							rowValues.insert(full, v.x);
							break;
						}
						case parameterContainer::typeVector4:
						{
							if (g.srcType == parameterContainer::typeNull)
							{
								const QString conv =
									ApplyLegacyAnimValue(t.valueConv, cells[g.firstCol], t, *parSaved, rowValues);
								const QStringList parts = conv.split(' ', Qt::SkipEmptyParts);
								auto pd4 = [&](int k, double fallback) -> double
								{
									return k < parts.size()
													 ? systemData.locale.toDouble(everyLocaleDouble(parts.at(k)))
													 : fallback;
								};
								CVector4 v;
								v.x = pd4(0, 0.0);
								v.y = pd4(1, v.x);
								v.z = pd4(2, v.x);
								v.w = pd4(3, v.x);
								cont->Set(pname, v);
								rowValues.insert(full, v.x);
								break;
							}
							CVector4 v(cellDouble(g.firstCol), cellDouble(g.firstCol + 1),
								cellDouble(g.firstCol + 2), cellDouble(g.firstCol + 3));
							cont->Set(pname, v);
							rowValues.insert(full, v.x);
							break;
						}
						case parameterContainer::typeRgb:
						{
							if (g.srcType != parameterContainer::typeRgb)
							{
								// only merged _R/_G/_B groups may feed an RGB track; a scalar
								// colour column has no faithful interpretation - leave empty
								cont->SetEmpty(pname);
								break;
							}
							sRGB v;
							v.R = cells[g.firstCol].toInt();
							v.G = cells[g.firstCol + 1].toInt();
							v.B = cells[g.firstCol + 2].toInt();
							cont->Set(pname, v);
							break;
						}
						case parameterContainer::typeDouble:
						{
							const QString conv =
								ApplyLegacyAnimValue(t.valueConv, cells[g.firstCol], t, *parSaved, rowValues);
							const double v = systemData.locale.toDouble(everyLocaleDouble(conv));
							cont->Set(pname, v);
							rowValues.insert(full, v);
							break;
						}
						default:
						{
							// int / string / bool cells: converted text written raw (Set parses)
							const QString conv = ApplyLegacyAnimValue(
								t.valueConv, DecodeText(cells[g.firstCol]), t, *parSaved, rowValues);
							cont->Set(pname, conv);
							if (dst.varType == parameterContainer::typeInt)
							{
								rowValues.insert(full, conv.toDouble());
							}
							break;
						}
					}
				}
			}
		}

		frames->AddFrame(par, fractPar, numberOfSubFrames);
	}

	// ------------------------------------------------------------------
	// 7. interpolation row: mapped positionally over the SOURCE groups,
	//    fan-out inherits the morph, rejected groups still consume (F4.6)
	// ------------------------------------------------------------------
	if (!interpolationLine.isEmpty())
	{
		std::shared_ptr<cKeyframes> keyframes = std::dynamic_pointer_cast<cKeyframes>(frames);
		if (!keyframes)
		{
			if (!quiet)
			{
				cErrorMessage::showMessage(
					QObject::tr("Interpolation row is allowed only in the keyframes section"),
					cErrorMessage::errorMessage);
			}
			rowError = true;
		}
		else
		{
			const QStringList parts = interpolationLine.split(';');
			if (parts.size() - 1 != groups.size())
			{
				if (fileVersion >= 2.35)
				{
					if (!quiet)
					{
						cErrorMessage::showMessage(
							QObject::tr("Wrong number of interpolation columns"), cErrorMessage::errorMessage);
					}
					rowError = true;
				}
				else
				{
					WriteLog(QObject::tr("Animation import: interpolation row size does not "
															 "match the column count, morph types left at defaults"),
						2);
				}
			}
			if (!rowError)
			{
				for (int gi = 0; gi < groups.size() && gi + 1 < parts.size(); ++gi)
				{
					parameterContainer::enumMorphType morphType = parameterContainer::morphNone;
					if (parts[gi + 1] == "morphLinear")
						morphType = parameterContainer::morphLinear;
					else if (parts[gi + 1] == "morphLinearAngle")
						morphType = parameterContainer::morphLinearAngle;
					else if (parts[gi + 1] == "morphCatMullRom")
						morphType = parameterContainer::morphCatMullRom;
					else if (parts[gi + 1] == "morphCatMullRomAngle")
						morphType = parameterContainer::morphCatMullRomAngle;
					else if (parts[gi + 1] == "morphAkima")
						morphType = parameterContainer::morphAkima;
					else if (parts[gi + 1] == "morphAkimaAngle")
						morphType = parameterContainer::morphAkimaAngle;
					else if (parts[gi + 1] == "morphCubic")
						morphType = parameterContainer::morphCubic;
					else if (parts[gi + 1] == "morphCubicAngle")
						morphType = parameterContainer::morphCubicAngle;
					else if (parts[gi + 1] == "morphSteffen")
						morphType = parameterContainer::morphSteffen;
					else if (parts[gi + 1] == "morphSteffenAngle")
						morphType = parameterContainer::morphSteffenAngle;
					for (const sAnimDst &dst : groups[gi].dsts)
					{
						if (dst.trackIndex >= 0)
						{
							keyframes->ChangeMorphType(dst.trackIndex, morphType);
						}
					}
				}
			}
		}
	}

	// restore the baseline containers (the rows were written into them temporarily)
	*par = *parSaved;
	*fractPar = *fractSaved;

	// ------------------------------------------------------------------
	// 8. summary report of the discarded columns (decision D-006 / F5.5)
	// ------------------------------------------------------------------
	if (!rejectedAnimColumns.isEmpty())
	{
		WriteLog(QObject::tr("Animation import: dropped legacy animation tracks: ")
							 + rejectedAnimColumns.join(", "),
			2);
		if (!quiet)
		{
			cErrorMessage::showMessage(
				QObject::tr("Some animated parameters of this old settings file have no counterpart in the "
										"objects tree and were dropped from the animation:\n")
					+ rejectedAnimColumns.join("\n"),
				cErrorMessage::warningMessage);
		}
		rejectedAnimColumns.clear(); // per-section report
	}

	return !rowError;
}

/**
 * Rewrites the parameter key of a buffered animsound_* line using the track map collected
 * by DecodeAnimationSection. Fan-out destinations duplicate the line; component suffixes
 * (_x/_y/_z/_w/_R/_G/_B) are preserved. Keys not present in the map are returned
 * unchanged (native >= 2.35 files, or tracks from other load paths).
 */
QStringList cSettings::rewriteAnimSoundLine(const QString &line) const
{
	QStringList outLines;
	const QString trimmed = line.trimmed();
	if (!trimmed.startsWith("animsound_"))
	{
		outLines.append(line);
		return outLines;
	}

	const int sp = trimmed.indexOf(' ');
	if (sp < 0)
	{
		outLines.append(line);
		return outLines;
	}
	const QString name = trimmed.left(sp);
	const QString rest = trimmed.mid(sp); // " value;"

	static const QStringList comps = {"_x", "_y", "_z", "_w", "_R", "_G", "_B"};
	QString bestOld;
	QString bestComp;
	for (auto it = legacyTrackRenames.constBegin(); it != legacyTrackRenames.constEnd(); ++it)
	{
		const QString &oldFull = it.key();
		if (name.endsWith("_" + oldFull) && oldFull.size() > bestOld.size())
		{
			bestOld = oldFull;
			bestComp.clear();
		}
		else
		{
			for (const QString &c : comps)
			{
				if (name.endsWith("_" + oldFull + c)
						&& (oldFull.size() + c.size()) > (bestOld.size() + bestComp.size()))
				{
					bestOld = oldFull;
					bestComp = c;
				}
			}
		}
	}

	if (bestOld.isEmpty())
	{
		outLines.append(line);
		return outLines;
	}

	const QString fieldPart =
		name.left(name.size() - bestOld.size() - bestComp.size()); // "animsound_<field>_"
	for (const QString &newFull : legacyTrackRenames.values(bestOld))
	{
		outLines.append(fieldPart + newFull + bestComp + rest);
	}
	return outLines;
}

QString cSettings::GetSettingsText() const
{

	// Returns the prepared settings text, or empty string if not yet prepared.
	if (textPrepared)
	{
		return settingsText;
	}
	else
	{
		return QString();
	}
}

QString cSettings::everyLocaleDouble(QString txt)
{
	// Converts decimal separators in a numeric string to match the current system locale.
	QString txtOut;
	// Convert '.' to ',' for locales that use comma as decimal separator
	if (systemData.decimalPoint == ',') txtOut = txt.replace('.', ',');
	// Convert ',' to '.' for locales that use dot as decimal separator
	if (systemData.decimalPoint == '.') txtOut = txt.replace(',', '.');
	return txtOut;
}
