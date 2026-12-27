/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2017-24 Mandelbulber Team     §R-==%w["'~5]m%=L.=~5N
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
 * cFormulaComboBox - Formula Combobox for the selection of the used formula
 * This is a combobox with icons and autocomplete for fast formula access
 * The item list gets populated with the populateItemsFromFractalList()
 *
 * autocomplete adopted from here:
 * http://stackoverflow.com/questions/4827207/how-do-i-filter-the-pyqt-qcombobox-items-based-on-the-text-input
 */

#ifndef MANDELBULBER2_QT_FORMULA_COMBO_BOX_H_
#define MANDELBULBER2_QT_FORMULA_COMBO_BOX_H_

#include <QComboBox>
#include <QCompleter>
#include <QSortFilterProxyModel>

#include "common_my_widget_wrapper.h"

#include "formula/definition/all_fractal_list.hpp"

// filter for the search in the list of formulas, which leaves out hidden formulas
class cFormulaFilterModel : public QSortFilterProxyModel
{
public:
	using QSortFilterProxyModel::QSortFilterProxyModel;

protected:
	bool filterAcceptsRow(int sourceRow, const QModelIndex &sourceParent) const override;
};

class cFormulaComboBox : public QComboBox, public CommonMyWidgetWrapper
{
	Q_OBJECT

public:
	explicit cFormulaComboBox(QWidget *parent = nullptr);
	~cFormulaComboBox() override;
	void setModel(QAbstractItemModel *model) override;
	void setModelColumn(int visibleColumn);
	void populateItemsFromFractalList(QList<cAbstractFractal *> fractals,
		QList<QPair<int, QString> /* */> insertHeader, int randomSeedForColors);

	void resetToDefault() override;
	QString getDefaultAsString() override;
	QString getFullParameterName() override;
	void UpdateScriptAppearance(bool hasScript) override;

	static QStringList GetFavourites();
	static void SetFavourites(const QStringList &favourites);

	// Hidden formulas are only left out of the list which is shown to the user. They stay in the
	// model, so settings which use them still work.
	static QStringList GetHiddenFormulas();
	static void SetHiddenFormulas(const QStringList &hiddenFormulas);
	// Names from the previous list which are not in the list of formulas of this build (for example
	// the custom formula without OpenCL). They have to stay hidden in the other build.
	static QStringList GetUnknownHiddenFormulas(
		const QStringList &hiddenFormulas, const QList<cAbstractFractal *> &fractals);

	static constexpr int hiddenRole = Qt::UserRole + 1;

protected:
	void paintEvent(QPaintEvent *event) override;
	void contextMenuEvent(QContextMenuEvent *event) override;

private slots:
	void onCompleterActivated(QString text);
	void slotToggleFavourite();
	void slotChooseVisibleFormulas();

private:
	QIcon GetIconFromCache(const QString &filename);
	int GetDefault();
	QString GetCurrentInternalName() const;
	void InsertFavourites();
	void ApplyHiddenFormulas();
	void RefreshItems();

	QSortFilterProxyModel *pFilterModel;
	QCompleter *completer;
	int defaultValue;

	// arguments of the last populateItemsFromFractalList() call, used to rebuild the list
	QList<cAbstractFractal *> fractalList;
	QList<QPair<int, QString> /* */> headerList;
	int colorSeed;

	static QMap<QString, QIcon> iconCache;
	static QList<cFormulaComboBox *> instances;
};

#endif /* MANDELBULBER2_QT_FORMULA_COMBO_BOX_H_ */
