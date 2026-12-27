/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-17 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * Authors: Robert Pancoast (rpancoast77@gmail.com)
 *
 * Animated parameters which are left from a formula that was replaced by another one
 */

#include "unused_animation_parameters.h"

#include <algorithm>

#include <QFile>
#include <QMap>
#include <QMessageBox>
#include <QRegularExpression>
#include <QXmlStreamReader>

#include "animation_frames.hpp"
#include "fractal_container.hpp"
#include "fractal_enums.h"
#include "parameters.hpp"
#include "system_directories.hpp"

#include "formula/definition/all_fractal_list.hpp"

namespace
{
// The parameter is edited by one of the widgets
bool IsParameterInPanel(const QString &parameterName, const QStringList &widgetNames)
{
	for (const QString &name : widgetNames)
	{
		if (name == parameterName) return true;
		// components: _x, _y, _z, _w
		if (name.size() == parameterName.size() + 2 && name.startsWith(parameterName + "_"))
			return true;
	}
	return false;
}

QString Simplified(QString name)
{
	return name.remove('_').toLower();
}

// member of sFractal, for example mandelbox.color.factorR
struct sMember
{
	QString group; // mandelbox
	QString name;	 // factorr
	bool isColor;
};

// Compares the parameter with the members of sFractal in the code of the formula, for example
// transf_scaleA_1 with transformCommon.scaleA1. Members which are calculated from other ones (see
// sFractal::RecalculateFractalParams()) have different names, so these groups are compared as a
// whole. It's better to keep an unused parameter than to remove a used one.
bool IsParameterInCode(const QString &parameterName, const QList<sMember> &members)
{
	static const QMap<QString, QString> prefixes({{"transformCommon", "transf"},
		{"analyticDE", "analyticde"}, {"IFS", "ifs"}, {"mandelbox", "mandelbox"},
		{"mandelboxVary4D", "mandelboxvary"}, {"foldColor", "foldcolor"}});
	static const QStringList calculatedAngle({"cosa", "cosb", "cosc", "sina", "sinb", "sinc"});
	const auto isRadius = [](const QString &name)
	{
		return name.contains("minr") || name.contains("maxr") || name.contains("mbox")
					 || name.contains("sqtr") || name.contains("minimumradius");
	};
	const QString parameter = Simplified(parameterName);

	for (const sMember &member : members)
	{
		const QString &group = member.group;
		const QString &name = member.name;
		if (group == "bulb")
		{
			if (parameter == name) return true;
			continue;
		}
		if (!parameter.startsWith(prefixes.value(group))) continue;
		if (group == "mandelbox"
				&& (name.isEmpty() || member.isColor || name.contains("r2") || name.contains("factor")
						|| name.contains("rot") || name.contains("spherical")))
			return true;
		if (name.isEmpty()) continue;

		if (parameter.endsWith(name) || parameter.endsWith(name + "false")
				|| parameter.endsWith(name + "true"))
			return true;
		if (name.contains("rot") && parameter.contains("rot")) return true;
		if (calculatedAngle.contains(name) && parameter.contains("angledeg")) return true;
		if (isRadius(name) && isRadius(parameter)) return true;
		if (name.startsWith("inv") && parameter.contains("inv")) return true;
		if (name.startsWith("additionconstant") && parameter.contains("additionconstant")) return true;
	}
	return false;
}

// Finds the parameters which are used by the formula of the slot. Returns false when they aren't
// known.
bool FindParametersOfFormula(
	int formula, std::shared_ptr<const cParameterContainer> slotParams, QStringList &names)
{
	names.clear();
	if (formula == fractal::none) return true;

	for (const cAbstractFractal *item : newFractalList)
	{
		if (item->getInternalId() != formula) continue;
		if (item->getInternalName() == "custom") return false;
		return FindUsedParameters(QString::fromStdString(item->getUiFilename()),
			QString::fromStdString(item->getOpenCLFilename()), slotParams, names);
	}
	return false;
}

// parameters which belong to the slot and not to the formula, or which are used for all formulas in
// the calculation of the distance and the color
bool IsParameterOfSlot(const QString &parameterName)
{
	static const QStringList names({"formula_iterations", "formula_weight", "formula_start_iteration",
		"formula_stop_iteration", "formula_material_id", "fractal_enable", "dont_add_c_constant",
		"check_for_bailout", "julia_mode", "julia_c", "fractal_constant_factor", "initial_waxis",
		"analyticDE_tweak_005", "analyticDE_offset_1", "transf_spheres_enabled", "transf_folding_value",
		"mandelbox_color_R"});
	return names.contains(parameterName);
}

QString AllScripts(std::shared_ptr<const cParameterContainer> params,
	std::shared_ptr<const cFractalContainer> fractalParams)
{
	QString scripts;
	auto addScripts = [&scripts](const cParameterContainer &container)
	{
		for (const QString &name : container.GetListOfParameters())
			if (container.HasScript(name)) scripts += container.GetScript(name) + "\n";
	};
	addScripts(*params);
	for (int slot = 0; slot < fractalParams->size(); slot++)
		addScripts(*fractalParams->at(slot));
	return scripts;
}
} // namespace

bool FindUsedParameters(const QString &uiFilename, const QString &codeFilename,
	std::shared_ptr<const cParameterContainer> slotParams, QStringList &names)
{
	names.clear();

	QFile uiFile(uiFilename);
	if (!uiFile.open(QIODevice::ReadOnly)) return false;
	QStringList widgetNames;
	QXmlStreamReader xml(&uiFile);
	while (!xml.atEnd())
	{
		if (xml.readNext() != QXmlStreamReader::StartElement || xml.name() != QString("widget"))
			continue;
		// the name is made of the type of the widget and the name of the parameter
		const QString name = xml.attributes().value("name").toString();
		const int separator = name.indexOf('_');
		if (separator > 0) widgetNames.append(name.mid(separator + 1));
	}
	if (xml.hasError()) return false;

	// some formulas use parameters which are missing in their panel
	QFile codeFile(codeFilename);
	if (!codeFile.open(QIODevice::ReadOnly)) return false;
	const QString code = QString::fromUtf8(codeFile.readAll());
	if (!code.contains("fractal")) return false;
	QStringList members;
	static const QRegularExpression member(
		"fractal->(\\w+(?:\\[[^\\]]*\\])*(?:\\.\\w+(?:\\[[^\\]]*\\])*)*)");
	QRegularExpressionMatchIterator matches = member.globalMatch(code);
	while (matches.hasNext())
	{
		QString name = matches.next().captured(1);
		name.remove(QRegularExpression("\\[[^\\]]*\\]"));
		name.remove(QRegularExpression("\\.[xyzw]$"));
		if (!members.contains(name)) members.append(name);
	}

	QList<sMember> membersInCode;
	for (const QString &name : members)
	{
		const QString nameInGroup = name.section('.', 1);
		membersInCode.append({name.section('.', 0, 0), Simplified(nameInGroup.section('.', -1)),
			nameInGroup.startsWith("color")});
	}

	bool panelKnown = false;
	for (const QString &name : slotParams->GetListOfParameters())
	{
		const bool inPanel = IsParameterInPanel(name, widgetNames);
		if (inPanel) panelKnown = true;
		if (inPanel || IsParameterInCode(name, membersInCode)
				|| (name == "mandelbox_scale" && code.contains("actualScale")))
			names.append(name);
	}
	// every panel has parameters, so a file without any of them says nothing about the formula
	return panelKnown;
}

QStringList FindUnusedFormulaParameters(const cAnimationFrames &frames,
	std::shared_ptr<const cParameterContainer> params,
	std::shared_ptr<const cFractalContainer> fractalParams)
{
	QStringList unused;
	const QString scripts = AllScripts(params, fractalParams);
	const QList<cAnimationFrames::sParameterDescription> parameters = frames.GetListOfParameters();
	for (int slot = 0; slot < fractalParams->size(); slot++)
	{
		const QString containerName = QString("fractal%1").arg(slot);
		// when the formula changes during the animation, another formula can need the parameters
		if (fractalParams->at(slot)->HasScript("formula")) continue;
		if (std::any_of(parameters.begin(), parameters.end(),
					[&containerName](const cAnimationFrames::sParameterDescription &parameter)
					{
						return parameter.containerName == containerName && parameter.parameterName == "formula";
					}))
			continue;
		QStringList names;
		bool namesRead = false;
		for (const cAnimationFrames::sParameterDescription &parameter : parameters)
		{
			if (parameter.containerName != containerName || parameter.parameterName == "formula"
					|| IsParameterOfSlot(parameter.parameterName))
				continue;
			// the name in a script can have another number of the slot, so the slot is not compared
			if (scripts.contains(parameter.parameterName)
					|| fractalParams->at(slot)->HasScript(parameter.parameterName))
				continue;
			if (!namesRead)
			{
				if (!FindParametersOfFormula(
							fractalParams->at(slot)->Get<int>("formula"), fractalParams->at(slot), names))
					break;
				namesRead = true;
			}
			if (!names.contains(parameter.parameterName))
				unused.append(containerName + "_" + parameter.parameterName);
		}
	}
	return unused;
}

QStringList AskToRemoveUnusedFormulaParameters(const cAnimationFrames &frames,
	std::shared_ptr<const cParameterContainer> params,
	std::shared_ptr<const cFractalContainer> fractalParams, QWidget *parent)
{
	const QStringList unused = FindUnusedFormulaParameters(frames, params, fractalParams);
	if (unused.isEmpty()) return QStringList();

	const int maxNumberInMessage = 15;
	QString list = unused.mid(0, maxNumberInMessage).join("\n");
	if (unused.size() > maxNumberInMessage) list += "\n...";

	QMessageBox messageBox(QMessageBox::Question, QObject::tr("Unused animated parameters"),
		QObject::tr("%1 animated parameter(s) don't belong to the formula which is now selected in the "
								"slot:\n\n%2\n\nRemove them from the animation?\n"
								"Position, rotation and other parameters of the object are kept.")
			.arg(unused.size())
			.arg(list),
		QMessageBox::Yes | QMessageBox::No, parent);
	if (unused.size() > maxNumberInMessage) messageBox.setDetailedText(unused.join("\n"));
	if (messageBox.exec() != QMessageBox::Yes) return QStringList();
	return unused;
}
