/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2014-18 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * MyUiLoader class - extension for QUiLoader class
 */

#include "my_ui_loader.h"

#include <algorithm>

#include <QGridLayout>

#include "qt/file_select_widget.h"
#include "qt/material_selector.h"
#include "qt/my_check_box.h"
#include "qt/my_color_button.h"
#include "qt/my_combo_box.h"
#include "qt/my_double_spin_box.h"
#include "qt/my_group_box.h"
#include "qt/my_line_edit.h"
#include "qt/my_spin_box.h"

MyUiLoader::~MyUiLoader() = default;

QWidget *MyUiLoader::createWidget(const QString &className, QWidget *parent, const QString &name)
{
	QWidget *widget;

	if (className == QString("MyLineEdit"))
	{
		widget = new MyLineEdit(parent);
		widget->setObjectName(name);
	}
	else if (className == QString("MySpinBox"))
	{
		widget = new MySpinBox(parent);
		widget->setObjectName(name);
	}
	else if (className == QString("MyDoubleSpinBox"))
	{
		widget = new MyDoubleSpinBox(parent);
		widget->setObjectName(name);
	}
	else if (className == QString("MyCheckBox"))
	{
		widget = new MyCheckBox(parent);
		widget->setObjectName(name);
	}
	else if (className == QString("MyGroupBox"))
	{
		widget = new MyGroupBox(parent);
		widget->setObjectName(name);
	}
	else if (className == QString("MyColorButton"))
	{
		widget = new MyColorButton(parent);
		widget->setObjectName(name);
	}
	else if (className == QString("FileSelectWidget"))
	{
		widget = new FileSelectWidget(parent);
		widget->setObjectName(name);
	}
	else if (className == QString("cMaterialSelector"))
	{
		widget = new cMaterialSelector(parent);
		widget->setObjectName(name);
	}
	else if (className == QString("MyComboBox"))
	{
		widget = new MyComboBox(parent);
		widget->setObjectName(name);
	}
	else
	{
		widget = QUiLoader::createWidget(className, parent, name);
	}
	return widget;
}

void MyUiLoader::CollectWidgetsInLayoutOrder(const QLayout *layout, QList<QWidget *> *widgets)
{
	QList<int> order;
	for (int i = 0; i < layout->count(); i++)
		order.append(i);

	// items of a grid are stored in the order in which they were added
	if (const QGridLayout *grid = qobject_cast<const QGridLayout *>(layout))
	{
		auto position = [grid](int index)
		{
			int row, column, rowSpan, columnSpan;
			grid->getItemPosition(index, &row, &column, &rowSpan, &columnSpan);
			return std::make_pair(row, column);
		};
		std::stable_sort(
			order.begin(), order.end(), [&position](int a, int b) { return position(a) < position(b); });
	}

	for (const int i : order)
	{
		QLayoutItem *item = layout->itemAt(i);
		if (QWidget *widget = item->widget())
		{
			if (widget->focusPolicy() & Qt::TabFocus) widgets->append(widget);
			if (widget->layout()) CollectWidgetsInLayoutOrder(widget->layout(), widgets);
		}
		else if (item->layout())
		{
			CollectWidgetsInLayoutOrder(item->layout(), widgets);
		}
	}
}

void MyUiLoader::SetTabOrderFromLayout(const QWidget *panel)
{
	if (!panel || !panel->layout()) return;

	QList<QWidget *> widgets;
	CollectWidgetsInLayoutOrder(panel->layout(), &widgets);
	for (int i = 1; i < widgets.size(); i++)
		QWidget::setTabOrder(widgets.at(i - 1), widgets.at(i));
}
