/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2024 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * TODO: description
 */

#ifndef MANDELBULBER2_SRC_SCRIPTS_H_
#define MANDELBULBER2_SRC_SCRIPTS_H_

#include <memory>

#include <QString>
#include <QStringList>

class cParameterContainer;
class cFractalContainer;
class cOneParameter;

class cScripts
{
public:
	cScripts();
	static QString EvaluateAll(const std::shared_ptr<cParameterContainer> params,
		const std::shared_ptr<cFractalContainer> fractal);
	static QString EvaluateParameter(const std::shared_ptr<cParameterContainer> &params,
		const std::shared_ptr<cFractalContainer> fractal, const QString &parameterName,
		cOneParameter &parameter, QString &error, QString &evaluation);

private:
	// listOfEvaluated contains the parameters which are being evaluated at the moment
	static QString EvaluateParameter(const std::shared_ptr<cParameterContainer> &params,
		const std::shared_ptr<cFractalContainer> fractal, const QString &parameterName,
		cOneParameter &parameter, QString &error, QString &evaluation, QStringList &listOfEvaluated,
		bool &loopFound);
	static double EvaluateScript(
		const QString &script, const QString &parameterName, QString &error, QString &evaluation);
};

#endif /* MANDELBULBER2_SRC_SCRIPTS_H_ */
