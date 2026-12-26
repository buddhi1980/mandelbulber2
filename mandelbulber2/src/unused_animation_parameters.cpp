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
 * Authors: Krzysztof Marczak (buddhi1980@gmail.com)
 *
 * Animated parameters which are left from a formula that was replaced by another one
 */

#include "unused_animation_parameters.h"

#include <QFile>
#include <QMessageBox>
#include <QXmlStreamReader>

#include "animation_frames.hpp"
#include "fractal_container.hpp"
#include "fractal_enums.h"
#include "system_directories.hpp"

#include "formula/definition/all_fractal_list.hpp"

namespace
{
// Names of the parameters which can be edited in the settings of the formula. Vectors and colors
// are listed with the names of their components (offset_x). Returns false when they aren't known.
bool ReadParametersOfFormula(int formula, QStringList &names)
{
	names.clear();
	if (formula == fractal::none) return true;

	for (const cAbstractFractal *item : newFractalList)
	{
		if (item->getInternalId() != formula) continue;
		if (item->getInternalName() == "custom") return false;

		QFile file(QString::fromStdString(item->getUiFilename()));
		if (!file.open(QIODevice::ReadOnly)) return false;
		QXmlStreamReader xml(&file);
		while (!xml.atEnd())
		{
			if (xml.readNext() != QXmlStreamReader::StartElement || xml.name() != QString("widget"))
				continue;
			// the name is made of the type of the widget and the name of the parameter
			const QString name = xml.attributes().value("name").toString();
			const int separator = name.indexOf('_');
			if (separator > 0) names.append(name.mid(separator + 1));
		}
		return !xml.hasError();
	}
	return false;
}

bool IsParameterOfFormula(const QString &parameterName, const QStringList &names)
{
	for (const QString &name : names)
	{
		if (name == parameterName) return true;
		// components: _x, _y, _z, _w
		if (name.size() == parameterName.size() + 2 && name.startsWith(parameterName + "_"))
			return true;
	}
	return false;
}
} // namespace

QStringList FindUnusedFormulaParameters(
	const cAnimationFrames &frames, std::shared_ptr<const cFractalContainer> fractalParams)
{
	QStringList unused;
	const QList<cAnimationFrames::sParameterDescription> parameters = frames.GetListOfParameters();
	for (int slot = 0; slot < fractalParams->size(); slot++)
	{
		const QString containerName = QString("fractal%1").arg(slot);
		QStringList names;
		bool namesRead = false;
		for (const cAnimationFrames::sParameterDescription &parameter : parameters)
		{
			if (parameter.containerName != containerName || parameter.parameterName == "formula")
				continue;
			if (!namesRead)
			{
				if (!ReadParametersOfFormula(fractalParams->at(slot)->Get<int>("formula"), names)) break;
				namesRead = true;
			}
			if (!IsParameterOfFormula(parameter.parameterName, names))
				unused.append(containerName + "_" + parameter.parameterName);
		}
	}
	return unused;
}

bool AskToRemoveUnusedFormulaParameters(std::shared_ptr<cAnimationFrames> frames,
	std::shared_ptr<const cFractalContainer> fractalParams, QWidget *parent)
{
	const QStringList unused = FindUnusedFormulaParameters(*frames, fractalParams);
	if (unused.isEmpty()) return false;

	const int maxNumberInMessage = 15;
	QString list = unused.mid(0, maxNumberInMessage).join("\n");
	if (unused.size() > maxNumberInMessage) list += "\n...";

	const QMessageBox::StandardButton reply = QMessageBox::question(parent,
		QObject::tr("Unused animated parameters"),
		QObject::tr("%1 animated parameter(s) don't belong to the formula which is now selected in the "
								"slot:\n\n%2\n\nRemove them from the animation?\n"
								"Position, rotation and other parameters of the object are kept.")
			.arg(unused.size())
			.arg(list),
		QMessageBox::Yes | QMessageBox::No);
	if (reply != QMessageBox::Yes) return false;

	for (const QString &name : unused)
	{
		frames->RemoveAnimatedParameter(name);
	}
	return true;
}
