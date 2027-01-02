/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * test of the values which are given with the command line option --override
 */

#include "test.hpp"

#include <QLocale>

#include "fractal_container.hpp"
#include "initparameters.hpp"
#include "parameters.hpp"
#include "system_data.hpp"

void Test::overrideValueText() const
{
	std::shared_ptr<cParameterContainer> par(new cParameterContainer);
	par->SetContainerName("main");
	InitParams(par);
	InitMaterialParams(1, par);
	std::shared_ptr<cParameterContainer> parFractal(new cParameterContainer);
	parFractal->SetContainerName("fractal0");
	InitFractalParams(parFractal);

	// every parameter accepts the text which is written to the settings files, and every choice
	for (const auto &container : {par, parFractal})
	{
		for (const QString &name : container->GetListOfParameters())
		{
			cOneParameter parameter = container->GetAsOneParameter(name);
			const QString written = parameter.Get<QString>(valueActual);
			QString text = written;
			QVERIFY2(parameter.ParseUserText(&text), qPrintable(name + ": " + written));
			parameter.Set(text, valueActual);
			QCOMPARE(parameter.Get<QString>(valueActual), written);

			const QStringList choices = parameter.GetEnumLookup();
			for (int i = 0; i < choices.size(); i++)
			{
				text = choices.at(i);
				QVERIFY2(parameter.ParseUserText(&text), qPrintable(name + ": " + choices.at(i)));
				parameter.Set(text, valueActual);
				QCOMPARE(parameter.Get<int>(valueActual), i);
			}
		}
	}

	struct sCase
	{
		QString name;
		QString text;
		QString result; // empty when the text has to be refused
	};
	const QList<sCase> cases = {{"opencl_mode", "full", "3"}, {"opencl_mode", " Limited ", "2"},
		{"opencl_mode", "1", "1"}, {"opencl_mode", "ful", ""}, {"opencl_mode", "", ""},
		{"image_width", "640", "640"}, {"image_width", "640px", ""}, {"image_width", "640.5", ""},
		{"image_width", "640 480", ""}, {"image_width", "99999999999", ""},
		{"DE_factor", "1e-3", "1e-3"}, {"DE_factor", "-2", "-2"}, {"DE_factor", "one", ""},
		{"DE_factor", "nan", ""}, {"DE_factor", "inf", ""}, {"camera", "1 nan 3", ""},
		{"DOF_enabled", "True", "1"}, {"DOF_enabled", "false", "0"}, {"DOF_enabled", "1", "1"},
		{"DOF_enabled", "yes", ""}, {"camera", "1  -2 3", "1 -2 3"}, {"camera", "1 2", "1 2"},
		{"camera", "1,2,3", ""}, {"camera", "1 x 3", ""}, {"camera", "1 2 3 4", ""},
		{"background_color_1", "ffff 0 80", "ffff 0 80"}, {"background_color_1", "red", ""},
		{"file_background", "a  file.jpg", "a  file.jpg"}, {"file_background", "", ""}};
	for (const sCase &c : cases)
	{
		const cOneParameter parameter = par->GetAsOneParameter(c.name);
		const QString description = c.name + "=" + c.text;
		QVERIFY2(!parameter.IsEmpty(), qPrintable(description));
		QString text = c.text;
		const bool isText = parameter.GetValueType() == typeString;
		QVERIFY2(
			parameter.ParseUserText(&text) == (isText || !c.result.isEmpty()), qPrintable(description));
		QCOMPARE(text, c.result.isEmpty() ? c.text : c.result);
	}

	// both decimal points are accepted in every language, as in the settings files; the program uses
	// the decimal point of the default locale for both (see InitSystem())
	QCOMPARE(systemData.decimalPoint, QString(QLocale().decimalPoint()));
	struct sRestoreDefaultLocale
	{
		QLocale locale;
		~sRestoreDefaultLocale() { QLocale::setDefault(locale); }
	} restoreDefaultLocale;
	for (QLocale locale :
		{QLocale(QLocale::German, QLocale::Germany), QLocale(QLocale::English, QLocale::UnitedStates)})
	{
		locale.setNumberOptions(QLocale::OmitGroupSeparator);
		QLocale::setDefault(locale);
		const auto stored = [&](const QString &name, QString text)
		{
			cOneParameter parameter = par->GetAsOneParameter(name);
			if (!parameter.ParseUserText(&text)) return QString("refused");
			parameter.Set(text, valueActual);
			// with the point, so that the results are the same in every language
			return parameter.GetValueType() == typeString
							 ? parameter.Get<QString>(valueActual)
							 : parameter.Get<QString>(valueActual).replace(',', '.');
		};
		for (const QString text : {"0.25", "0,25"})
			QCOMPARE(stored("DE_factor", text), QString("0.25"));
		for (const QString text : {"0.5 1 -2.25", "0,5 1 -2,25", "0.5 1 -2,25"})
			QCOMPARE(stored("camera", text), QString("0.5 1 -2.25"));
		// there are no separators of thousands
		for (const QString text : {"1.000,5", "1,000.5", "1.000.000", "1,000,000"})
			QCOMPARE(stored("DE_factor", text), QString("refused"));
		for (const QString text : {"1.000", "1,000"})
			QCOMPARE(stored("DE_factor", text), QString("1"));
		for (const QString text : {"640.5", "640,5", "1.000"})
			QCOMPARE(stored("image_width", text), QString("refused"));
		QCOMPARE(stored("file_background", "a.b,c.jpg"), QString("a.b,c.jpg"));
	}
}
