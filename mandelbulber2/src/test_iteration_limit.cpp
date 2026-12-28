/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2016-23 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * unit test for the maximum number of iterations in old settings files
 */

#include "test.hpp"

#include <memory>

#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "parameters.hpp"
#include "settings.hpp"

// N allows up to 99999 iterations, so the parameters which replace it need the same limit
void Test::settingsIterationLimit() const
{
	auto loadedIterations = [](const QString &version, const QString &lines)
	{
		std::shared_ptr<cParameterContainer> par(new cParameterContainer());
		std::shared_ptr<cFractalContainer> fractPar(new cFractalContainer());
		par->SetContainerName("main");
		InitParams(par);
		InitNodeParams(1, par);
		InitMaterialParams(1, par);
		for (int i = 0; i < fractPar->size(); i++)
		{
			fractPar->at(i)->SetContainerName(QString("fractal") + QString::number(i));
			InitFractalParams(fractPar->at(i));
		}
		cSettings settings(cSettings::formatCondensedText);
		settings.BeQuiet(true);
		settings.LoadFromString("# Mandelbulber settings file\n# version " + version
														+ "\n# only modified parameters\n[main_parameters]\n" + lines);
		if (!settings.Decode(par, fractPar)) return -1;
		return par->Get<int>("node_0001_formula_maxiter");
	};

	QCOMPARE(loadedIterations("2.34", "N 9999;\n"), 9999);
	QCOMPARE(loadedIterations("2.34", "N 10000;\n"), 10000);
	QCOMPARE(loadedIterations("2.34", "N 99999;\n"), 99999);
	// boolean mode of versions before 2.29, without a limit for each formula
	QCOMPARE(loadedIterations("2.28", "N 10000;\nboolean_operators true;\n"), 10000);
	QCOMPARE(loadedIterations("2.35", "node_0001_formula_maxiter 50000;\n"), 50000);
}
