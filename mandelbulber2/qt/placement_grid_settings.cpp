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
 * cPlacementGridSettings - settings of the 3D placement grid
 */

#include "placement_grid_settings.h"

#include "ui_placement_grid_settings.h"

#include "src/initparameters.hpp"
#include "src/parameters.hpp"
#include "src/system_data.hpp"

cPlacementGridSettings::cPlacementGridSettings(QWidget *parent)
		: QWidget(parent), ui(new Ui::cPlacementGridSettings)
{
	ui->setupUi(this);

	for (QCheckBox *checkBox : findChildren<QCheckBox *>())
	{
		connect(checkBox, &QCheckBox::toggled, this, &cPlacementGridSettings::signalChanged);
	}
	for (QLineEdit *lineEdit : findChildren<QLineEdit *>())
	{
		connect(lineEdit, &QLineEdit::textChanged, this, &cPlacementGridSettings::signalChanged);
	}
	connect(ui->pushButton_origin_at_target, &QPushButton::clicked, this,
		&cPlacementGridSettings::slotOriginAtTarget);
}

cPlacementGridSettings::~cPlacementGridSettings()
{
	delete ui;
}

sPlacementGridSettings cPlacementGridSettings::GetSettings() const
{
	auto value = [](const QLineEdit *lineEdit)
	{ return systemData.locale.toDouble(lineEdit->text()); };

	sPlacementGridSettings settings;
	settings.planeXY = ui->checkBox_placement_grid_xy->isChecked();
	settings.planeXZ = ui->checkBox_placement_grid_xz->isChecked();
	settings.planeYZ = ui->checkBox_placement_grid_yz->isChecked();
	settings.spacing = value(ui->logedit_placement_grid_spacing);
	settings.origin = CVector3(value(ui->vect3_placement_grid_origin_x),
		value(ui->vect3_placement_grid_origin_y), value(ui->vect3_placement_grid_origin_z));
	return settings;
}

void cPlacementGridSettings::slotOriginAtTarget()
{
	const CVector3 target = gPar->Get<CVector3>("target");
	ui->vect3_placement_grid_origin_x->setText(systemData.locale.toString(target.x, 'g', 15));
	ui->vect3_placement_grid_origin_y->setText(systemData.locale.toString(target.y, 'g', 15));
	ui->vect3_placement_grid_origin_z->setText(systemData.locale.toString(target.z, 'g', 15));
}
