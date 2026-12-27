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
 * Authors: Sebastian Jennen (jenzebas@gmail.com)
 *
 * MyCheckBox class - promoted QCheckBox widget with context menu
 */

#include "my_check_box.h"

#include <QPointer>

#include "src/parameters.hpp"

void MyCheckBox::resetToDefault()
{
	setChecked(defaultValue);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
	// The deprecated stateChanged(int) is still emitted on purpose: some widgets keep
	// old-style SIGNAL()/SLOT() connections to it. The deprecation warning is suppressed
	// locally so this file compiles warning-free on Qt >= 6.7.
	QT_WARNING_PUSH
	QT_WARNING_DISABLE_DEPRECATED
	emit stateChanged(defaultValue);
	QT_WARNING_POP
	// checkStateChanged(Qt::CheckState) is the modern replacement since Qt 6.7
	emit checkStateChanged(checkState());
#else
	emit stateChanged(defaultValue);
#endif
}

void MyCheckBox::paintEvent(QPaintEvent *event)
{
	QFont f = font();
	// set bold, if current checked state is non default
	f.setBold(isChecked() != GetDefault());
	setFont(f);
	QCheckBox::paintEvent(event);
}

QString MyCheckBox::getDefaultAsString()
{
	return defaultValue ? "true" : "false";
}

QString MyCheckBox::getFullParameterName()
{
	return parameterName;
}

bool MyCheckBox::GetDefault()
{
	if (parameterContainer && !gotDefault)
	{
		defaultValue = parameterContainer->GetDefault<bool>(parameterName);
		gotDefault = true;
		setToolTipText();
	}
	return defaultValue;
}

void MyCheckBox::contextMenuEvent(QContextMenuEvent *event)
{
	const bool wasChecked = isChecked();
	const QPointer<MyCheckBox> checkBox = this;
	CommonMyWidgetWrapper::contextMenuEvent(event);
	// "Reset to default" is a change made by the user, like a click
	if (checkBox && isChecked() != wasChecked) emit clicked(isChecked());
}

void MyCheckBox::UpdateScriptAppearance(bool hasScript)
{
	QFont f = font();
	f.setItalic(hasScript);
	setFont(f);
}
