/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2020 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * table with all parameters which are different from their default values
 */

#ifndef MANDELBULBER2_QT_CHANGED_PARAMETERS_DIALOG_H_
#define MANDELBULBER2_QT_CHANGED_PARAMETERS_DIALOG_H_

#include <memory>

#include <QDialog>

class QLineEdit;
class QTreeWidget;
class QTreeWidgetItem;
class cParameterContainer;

class cChangedParametersDialog : public QDialog
{
	Q_OBJECT

public:
	explicit cChangedParametersDialog(QWidget *parent = nullptr);

public slots:
	// reads the current settings and shows them
	void slotRefresh();

protected:
	void changeEvent(QEvent *event) override;

private slots:
	void slotFilter();
	void slotItemDoubleClicked(QTreeWidgetItem *item, int column);
	void slotItemChanged(QTreeWidgetItem *item, int column);
	void slotContextMenu(const QPoint &position);
	void slotResetSelected();

private:
	enum enumColumn
	{
		columnGroup,
		columnName,
		columnValue,
		columnDefault
	};

	static bool IsEditable(const QString &parameterName);
	void AddParameters(const QString &group, const std::shared_ptr<cParameterContainer> &container);
	std::shared_ptr<cParameterContainer> ContainerOfItem(const QTreeWidgetItem *item) const;
	static QString ExpectedValue(const std::shared_ptr<cParameterContainer> &container,
		const QString &name, const QString &value);
	void EditValue(QTreeWidgetItem *item);
	// checks the value first and shows a message when it isn't valid
	void SetValue(
		const std::shared_ptr<cParameterContainer> &container, const QString &name, QString value);
	// updates the main window and stores the new settings for undo
	void EndChange();
	// stores the settings with both animations for undo, if they were changed
	static void StoreAnimation();

	QLineEdit *lineEditFilter;
	QTreeWidget *treeWidget;
	bool updating = false;
};

#endif /* MANDELBULBER2_QT_CHANGED_PARAMETERS_DIALOG_H_ */
