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
 * cParameterKeys - keys which increase and decrease the values of parameters
 */

#ifndef MANDELBULBER2_QT_PARAMETER_KEYS_H_
#define MANDELBULBER2_QT_PARAMETER_KEYS_H_

#include <memory>

#include <QKeySequence>
#include <QList>
#include <QObject>
#include <QShortcut>
#include <QString>
#include <QWidget>

// forward declarations
class cParameterContainer;

class cParameterKeys : public QObject
{
	Q_OBJECT

public:
	struct sKeys
	{
		QString container;
		QString parameter; // with the axis for a part of a vector, for example camera_x
		QKeySequence up;
		QKeySequence down;
	};

	// The fields of the parameters are searched in the window. The mappings are read from params.
	// Without a window the mappings are only stored.
	cParameterKeys(QWidget *window, std::shared_ptr<cParameterContainer> params);
	~cParameterKeys() override;

	// the object of the main window, nullptr without user interface
	static cParameterKeys *Instance() { return instance; }

	static QList<sKeys> FromText(const QString &text);
	static QString ToText(const QList<sKeys> &list);

	// true for number fields in the window
	bool CanBeMapped(QWidget *field, const QString &container, const QString &parameter) const;
	sKeys GetKeys(const QString &container, const QString &parameter) const;
	void SetKeys(const sKeys &keys); // two empty keys delete the mapping
	// name of the function or parameter which already uses the key, empty when the key is free
	QString UsedBy(const QKeySequence &key, const QString &container, const QString &parameter) const;
	void StoreToParameters() const;
	void ShowDialog(QWidget *parent, const QString &container, const QString &parameter);

private:
	QString UsedByMapping(
		const QKeySequence &key, const QString &container, const QString &parameter) const;
	QWidget *FindField(const QString &container, const QString &parameter) const;
	void CreateShortcuts();
	void Step(const QString &container, const QString &parameter, Qt::Key arrow) const;

	static cParameterKeys *instance;
	QWidget *window;
	std::shared_ptr<cParameterContainer> params;
	QList<sKeys> mappings;
	QList<QShortcut *> shortcuts;
};

#endif /* MANDELBULBER2_QT_PARAMETER_KEYS_H_ */
