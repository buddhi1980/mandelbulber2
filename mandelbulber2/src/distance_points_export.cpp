/**
 * Mandelbulber v2, a 3D fractal generator       ,=#MKNmMMKmmßMNWy,
 *                                             ,B" ]L,,p%%%,,,§;, "K
 * Copyright (C) 2026 Mandelbulber Team        §R-==%w["'~5]m%=L.=~5N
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
 * distance points export - see the header for the description
 */

#include "distance_points_export.hpp"

#include <atomic>
#include <climits>
#include <clocale>
#include <cstdio>
#include <cstdlib>
#include <map>

#include <QElapsedTimer>
#include <QFile>
#include <QHash>
#include <QMutex>
#include <QFileInfo>
#include <QFuture>
#include <QTextStream>
#include <QThreadPool>
#include <QThread>
#include <QtConcurrent>

#include "animation_frames.hpp"
#include "calculate_distance.hpp"
#include "fractal_container.hpp"
#include "fractparams.hpp"
#include "hybrid_fractal_sequences.h"
#include "initparameters.hpp"
#include "keyframes.hpp"
#include "objects_tree.h"
#include "parameters.hpp"
#include "progress_text.hpp"
#include "render_data.hpp"
#include "scripts.h"
#include "system_data.hpp"
#include "write_log.hpp"

namespace
{

// The export runs its three heavy phases (CSV parsing, DE queries, result
// formatting) on a private QtConcurrent pool. QtConcurrent is used instead of
// OpenMP because the OpenMP runtime support on Windows is weak, while
// QThread::idealThreadCount() and the pool behave consistently everywhere.
// Work is taken from a shared atomic chunk counter, so chunks act like the
// dynamic scheduling that OpenMP provided: slow points cannot block the tail.

// Parsing millions of numbers through QLocale::toDouble() is very slow for a
// non-C locale and does not parallelize at all (Qt 6.11 serializes the system
// locale parsing, measured ~5x slower than QLocale::c() and slower on 24
// threads than on 1). The CSV grammar here is simple, so it gets a private
// fast path: sign, digits, the locale decimal separator, optional exponent.
// Anything else (group separators, native digits, inf/nan words, exotic
// locales) falls back to the authoritative QLocale parser. The inspection of
// each used locale is cached.
struct sLocaleParser
{
	QLocale locale;			// fallback and source of the grammar flags
	QChar decimalPoint; // the only accepted separator of the fast path
	bool fastOk;				// false when the locale needs non-ASCII handling
};

const sLocaleParser &localeParserFor(const QLocale &locale)
{
	static QMutex cacheMutex;
	static QHash<QString, sLocaleParser> cache;

	const QString key = locale.name();
	{
		const QMutexLocker lock(&cacheMutex);
		auto it = cache.constFind(key);
		if (it != cache.constEnd()) return *it;
	}

	sLocaleParser parser;
	parser.locale = locale;
	const QString sep = locale.decimalPoint();
	parser.decimalPoint = sep.isEmpty() ? QLatin1Char('.') : sep.at(0);
	// The app's default locale gets OmitGroupSeparator set in InitSystem(), so the
	// reference grammar is "no options at all", not QLocale(). A locale with any
	// number options (or non-standard signs/exponent) keeps using QLocale directly.
	const QString negSign = locale.negativeSign();
	const QString posSign = locale.positiveSign();
	parser.fastOk =
		locale.numberOptions() == QLocale::NumberOptions()
		&& (locale.exponential() == QLatin1String("E") || locale.exponential() == QLatin1String("e"))
		&& (parser.decimalPoint == QLatin1Char('.') || parser.decimalPoint == QLatin1Char(','))
		&& negSign == QLatin1String("-") && (posSign == QLatin1String("+") || posSign.isEmpty());
	const QMutexLocker lock(&cacheMutex);
	return *cache.insert(key, parser);
}

// strtod-compatible subset: [-]digits[.digits] or [.digits], optional e/E exponent.
// The decimal separator of the locale is normalized to '.' and parsed with the
// C-locale strtod_l: the process locale comes from setlocale(LC_ALL, "") in
// InitSystem(), so plain strtod() would reject the '.' and silently fall back to
// the slow QLocale path for every single number
double parseLocaleDouble(const QString &text, const sLocaleParser &parser, bool *ok)
{
	if (!parser.fastOk) return parser.locale.toDouble(text, ok);

	static void *cLocale = []
	{
#ifdef _MSC_VER
		return (void *)_create_locale(LC_NUMERIC, "C");
#else
		// glibc and mingw-w64 both provide LC_NUMERIC_MASK for newlocale()
		return (void *)newlocale(LC_NUMERIC_MASK, "C", (locale_t)0);
#endif
	}();
	if (cLocale == nullptr) return parser.locale.toDouble(text, ok);

	const int n = text.size();
	char buf[128];
	int m = 0;
	int i = 0;
	bool seenDigit = false;
	bool seenSep = false;

	if (i < n && (text.at(i) == QLatin1Char('-') || text.at(i) == QLatin1Char('+')))
		buf[m++] = text.at(i++).toLatin1();
	while (i < n)
	{
		const QChar c = text.at(i);
		if (c.unicode() >= '0' && c.unicode() <= '9')
		{
			if (m >= 120) return parser.locale.toDouble(text, ok);
			buf[m++] = c.toLatin1();
			seenDigit = true;
			++i;
		}
		else if (!seenSep && c == parser.decimalPoint)
		{
			buf[m++] = '.';
			seenSep = true;
			++i;
		}
		else
		{
			break;
		}
	}

	// optional exponent: 'e'/'E', optional sign, digits
	bool seenExp = false;
	if (i < n && seenDigit && (text.at(i) == QLatin1Char('e') || text.at(i) == QLatin1Char('E')))
	{
		buf[m++] = 'e';
		++i;
		seenExp = true;
		if (i < n && (text.at(i) == QLatin1Char('-') || text.at(i) == QLatin1Char('+')))
			buf[m++] = text.at(i++).toLatin1();
		bool expDigit = false;
		while (i < n && text.at(i).unicode() >= '0' && text.at(i).unicode() <= '9')
		{
			if (m >= 120) return parser.locale.toDouble(text, ok);
			buf[m++] = text.at(i++).toLatin1();
			expDigit = true;
		}
		if (!expDigit) return parser.locale.toDouble(text, ok);
	}

	if (!seenDigit || i != n) return parser.locale.toDouble(text, ok);
	buf[m] = '\0';

	char *end = nullptr;
	// MSVC's UCRT names the locale handle _locale_t; the unadorned locale_t is the
	// POSIX name available on glibc and mingw-w64 only
#ifdef _MSC_VER
	const double value = _strtod_l(buf, &end, (_locale_t)cLocale);
#else
	const double value = strtod_l(buf, &end, (locale_t)cLocale);
#endif
	if (end != buf + m)
	{
		// cannot happen for the accepted grammar, but keep QLocale authoritative
		return parser.locale.toDouble(text, ok);
	}
	if (ok) *ok = true;
	(void)seenExp;
	return value;
}

int parseLocaleInt(const QString &text, const sLocaleParser &parser, bool *ok)
{
	if (!parser.fastOk) return parser.locale.toInt(text, ok);
	// QString::toInt() handles exactly [-+]digits; anything else (native digits,
	// separators, spaces) keeps using the locale parser
	for (int i = (text.startsWith('-') || text.startsWith('+')) ? 1 : 0; i < text.size(); ++i)
	{
		if (text.at(i).unicode() < '0' || text.at(i).unicode() > '9')
			return parser.locale.toInt(text, ok);
	}
	bool conv = false;
	const int value = text.toInt(&conv);
	if (!conv) return parser.locale.toInt(text, ok);
	if (ok) *ok = true;
	return value;
}

int workerCount()
{
	return qMax(1, QThread::idealThreadCount());
}

// splits [0, items) into chunks of chunkSize and calls fn(begin, end) for each
// chunk on the pool threads, blocking until everything is done
template <typename Fn>
void runChunks(size_t items, size_t chunkSize, const Fn &fn)
{
	if (items == 0) return;
	if (chunkSize == 0) chunkSize = 1;
	const size_t numChunks = (items + chunkSize - 1) / chunkSize;

	QThreadPool pool;
	const int threads = qMin(workerCount(), static_cast<int>(qMin<size_t>(numChunks, INT_MAX)));
	pool.setMaxThreadCount(threads);

	std::atomic<size_t> nextChunk{0};
	QList<QFuture<void>> futures;
	futures.reserve(threads);
	for (int t = 0; t < threads; ++t)
	{
		futures.append(QtConcurrent::run(&pool,
			[&]()
			{
				for (;;)
				{
					const size_t c = nextChunk.fetch_add(1);
					if (c >= numChunks) break;
					const size_t begin = c * chunkSize;
					fn(begin, qMin<size_t>(begin + chunkSize, items));
				}
			}));
	}
	for (auto &future : futures)
	{
		future.waitForFinished();
	}
}

// true when the [start, end) range of the text contains only whitespace or
// starts with the '#' comment marker; checked without allocating a substring
bool isBlankOrComment(const QString &text, int start, int end)
{
	while (start < end && text.at(start).isSpace())
		++start;
	if (start >= end) return true;
	return text.at(start) == '#';
}

// parses one candidate data row (already known to be non-blank and not a
// comment) into the row record; appendedWarnings receives human-readable notes
void parseDataRow(const QString &line, int lineNumber, const sLocaleParser &parser,
	sDistanceQueryRow *row, QStringList *appendedWarnings)
{
	const QString trimmed = line.trimmed();
	row->rawLine = trimmed;

	QStringList fields;
	for (const QString &field : trimmed.split(';'))
		fields.append(field.trimmed());
	row->fieldCount = fields.size();

	if (fields.size() < 3 || fields.size() > 4)
	{
		row->valid = false;
		if (appendedWarnings)
			appendedWarnings->append(
				QObject::tr("line %1: expected 3 or 4 columns, got %2; the row "
										"will be echoed with empty results")
					.arg(lineNumber)
					.arg(fields.size()));
		return;
	}

	bool okX = false;
	bool okY = false;
	bool okZ = false;
	const double x = parseLocaleDouble(fields[0], parser, &okX);
	const double y = parseLocaleDouble(fields[1], parser, &okY);
	const double z = parseLocaleDouble(fields[2], parser, &okZ);
	if (!okX || !okY || !okZ)
	{
		row->valid = false;
		if (appendedWarnings)
			appendedWarnings->append(
				QObject::tr("line %1: cannot parse the point coordinates; the "
										"row will be echoed with empty results")
					.arg(lineNumber));
		return;
	}
	row->point = CVector3(x, y, z);
	row->valid = true;

	if (fields.size() == 4)
	{
		bool okFrame = false;
		const int frame = parseLocaleInt(fields[3], parser, &okFrame);
		if (!okFrame)
		{
			row->valid = false;
			if (appendedWarnings)
				appendedWarnings->append(
					QObject::tr("line %1: cannot parse the frame number; the "
											"row will be echoed with empty results")
						.arg(lineNumber));
			return;
		}
		row->frame = frame;
		row->hasFrame = true;
	}
}

} // namespace

cDistancePointsExport::cDistancePointsExport(const QString &inputFile, const QString &outputFile,
	enumDistanceMode mode, std::shared_ptr<cKeyframes> keyframes,
	std::shared_ptr<cAnimationFrames> animFrames, QObject *parent)
		: QObject(parent),
			inputFile(inputFile),
			outputFile(outputFile),
			mode(mode),
			keyframes(keyframes),
			animFrames(animFrames)
{
}

QString cDistancePointsExport::formatNumber(double value, const QLocale &locale)
{
	// 'g' with 15 significant digits, like the camera path export, but through the
	// locale so that the decimal separator matches the system settings. The C
	// locale formatter is used whenever the grammar allows it: locale formatting
	// of millions of values is otherwise a dominant cost.
	const sLocaleParser &parser = localeParserFor(locale);
	if (!parser.fastOk) return locale.toString(value, 'g', 15);
	QString text = QLocale::c().toString(value, 'g', 15);
	if (parser.decimalPoint != QLatin1Char('.')) text.replace(QLatin1Char('.'), parser.decimalPoint);
	return text;
}

bool cDistancePointsExport::ParseInputCsv(const QString &fileName, const QLocale &locale,
	std::vector<sDistanceQueryRow> *rows, QStringList *warnings, QString *errorMessage)
{
	// temporary phase instrumentation (MB_DISTANCE_PHASES), split of read/scan/parallel
	const bool instrument = qEnvironmentVariableIsSet("MB_DISTANCE_PHASES");
	QElapsedTimer t;
	if (instrument) t.start();
	qint64 readMs = 0;
	qint64 scanMs = 0;
	qint64 parallelMs = 0;

	QFile file(fileName);
	if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
	{
		if (errorMessage)
			*errorMessage = QObject::tr("Cannot open the points file: %1").arg(file.errorString());
		return false;
	}

	const QString all = QString::fromUtf8(file.readAll());
	file.close();
	if (instrument) readMs = t.restart();

	// single cheap scan over the raw text: collect the (start, length, line
	// number) of every non-blank, non-comment line without allocating substrings
	QVector<int> lineStarts;
	QVector<int> lineLengths;
	QVector<int> lineNumbers;
	{
		int pos = 0;
		int lineNumber = 1;
		const int total = all.size();
		while (pos <= total)
		{
			const int nl = all.indexOf('\n', pos);
			const int end = (nl < 0) ? total : nl;
			if (!isBlankOrComment(all, pos, end))
			{
				lineStarts.append(pos);
				lineLengths.append(end - pos);
				lineNumbers.append(lineNumber);
			}
			++lineNumber;
			if (nl < 0) break;
			pos = nl + 1;
		}
	}
	if (instrument) scanMs = t.restart();

	// the first candidate line decides whether the file starts with a header; it
	// is a header when its first three fields are not numbers in the given locale
	int firstData = 0;
	if (!lineStarts.isEmpty())
	{
		const QString firstLine = all.mid(lineStarts[0], lineLengths[0]).trimmed();
		QStringList fields;
		for (const QString &field : firstLine.split(';'))
			fields.append(field.trimmed());
		bool isHeader = fields.size() < 3;
		if (!isHeader)
		{
			bool okX = false;
			bool okY = false;
			locale.toDouble(fields[0], &okX);
			locale.toDouble(fields[1], &okY);
			isHeader = !okX || !okY;
		}
		if (isHeader)
		{
			if (warnings)
				warnings->append(QObject::tr("line %1: header detected, columns are: %2")
						.arg(lineNumbers[0])
						.arg(firstLine));
			firstData = 1;
		}
	}

	const int count = lineStarts.size() - firstData;
	rows->resize(count);
	if (count == 0)
	{
		if (errorMessage)
			*errorMessage = QObject::tr("The points file contains no data rows: %1").arg(fileName);
		return false;
	}

	// parsing of the numbers through the QLocale is the expensive part of the
	// file read; the rows are independent, so chunks run in parallel and each
	// one keeps its warnings separate to preserve the line order on merge
	const sLocaleParser &parser = localeParserFor(locale);
	const size_t numChunks = (static_cast<size_t>(count) + kParseChunkLines - 1) / kParseChunkLines;
	std::vector<QStringList> chunkWarnings(numChunks);
	runChunks(count, kParseChunkLines,
		[&](size_t begin, size_t end)
		{
			for (size_t i = begin; i < end; ++i)
			{
				const QString line = all.mid(lineStarts[i + firstData], lineLengths[i + firstData]);
				parseDataRow(line, lineNumbers[i + firstData], parser, &(*rows)[i],
					&chunkWarnings[i / kParseChunkLines]);
			}
		});
	if (instrument) parallelMs = t.restart();
	for (const QStringList &chunk : chunkWarnings)
		if (warnings) warnings->append(chunk);
	if (instrument)
		fprintf(stderr, "[phases-parse] read=%lldms prescan=%lldms parse-parallel=%lldms\n",
			(long long)readMs, (long long)scanMs, (long long)parallelMs);

	return true;
}

bool cDistancePointsExport::applyAnimationFrame(int frame, std::shared_ptr<cParameterContainer> par,
	std::shared_ptr<cFractalContainer> fractalPar, QString *errorMessage) const
{
	switch (mode)
	{
		case enumDistanceMode::keyframeMode:
		{
			const int totalFrames = keyframes->GetTotalNumberOfFrames();
			if (frame < 0 || frame >= totalFrames)
			{
				if (errorMessage)
					*errorMessage = QObject::tr(
						"frame %1 is out of range; the keyframe animation "
						"has %2 frames (valid: 0 - %3)")
														.arg(frame)
														.arg(totalFrames)
														.arg(totalFrames - 1);
				return false;
			}
			// the same steps as in cKeyframeAnimation::RenderKeyframes()
			par->Set("frame_no", frame);
			keyframes->GetInterpolatedFrameAndConsolidate(frame, par, fractalPar);
			break;
		}
		case enumDistanceMode::flightMode:
		{
			const int totalFrames = animFrames->GetNumberOfFrames();
			if (frame < 0 || frame >= totalFrames)
			{
				if (errorMessage)
					*errorMessage = QObject::tr(
						"frame %1 is out of range; the flight animation "
						"has %2 frames (valid: 0 - %3)")
														.arg(frame)
														.arg(totalFrames)
														.arg(totalFrames - 1);
				return false;
			}
			// the same steps as in cFlightAnimation::RenderFrame()
			animFrames->GetFrameAndConsolidate(frame, par, fractalPar);
			par->Set("frame_no", frame);
			break;
		}
		case enumDistanceMode::stillMode: break;
	}

	// scripts (and the "animation" evaluated parameters) are applied by the render
	// job for every frame, so do the same here (see cInterface::StartRender())
	cScripts::EvaluateAll(par, fractalPar);
	return true;
}

bool cDistancePointsExport::computeFrame(const std::vector<size_t> &rowIndexes,
	std::vector<sDistanceQueryRow> *rows, std::shared_ptr<cParameterContainer> par,
	std::shared_ptr<cFractalContainer> fractalPar, QString *errorMessage) const
{
	(void)errorMessage;

	// build the render scene exactly like the voxel/mesh export does, so the DE
	// queries use the same objects tree and fractal sequences as the renderer
	std::shared_ptr<sRenderData> renderData(new sRenderData);

	cObjectsTree objectsTree;
	objectsTree.CreateNodeDataFromParameters(par);
	renderData->nodesDataForRendering = objectsTree.GetNodeDataListForRendering();

	std::shared_ptr<cHybridFractalSequences> fractals(new cHybridFractalSequences());
	fractals->CreateSequences(par, fractalPar, renderData->nodesDataForRendering);

	std::shared_ptr<sParamRender> params(
		new sParamRender(par, &renderData->objectData, &renderData->nodesDataForRendering, fractalPar));

	renderData->hybridFractalSequences = *fractals;
	renderData->ValidateObjects();

	const int depth = GetObjectTreeRequiredStackDepth(renderData->nodesDataForRendering);

	// the points are queried in parallel; each pool thread keeps its own
	// traversal stack buffer in a thread_local, so CalculateDistance never
	// allocates inside the loop
	runChunks(rowIndexes.size(), kQueryChunkPoints,
		[&](size_t begin, size_t end)
		{
			thread_local std::vector<ObjectTreeStackFrame> objectStack;
			if (static_cast<int>(objectStack.size()) < depth) objectStack.resize(depth);

			for (size_t i = begin; i < end; ++i)
			{
				sDistanceQueryRow &row = (*rows)[rowIndexes[i]];

				// the distance threshold mirrors cRenderWorker::CalcDistThresh() for the
				// scene camera: it is the tolerance with which the ray marcher would call
				// this point a surface hit
				double distThresh;
				if (params->iterThreshMode)
					distThresh = (params->camera - row.point).Length() * params->resolution * params->fov;
				else if (params->constantDEThreshold)
					distThresh = params->DEThresh;
				else
					distThresh = (params->camera - row.point).Length() * params->resolution * params->fov
											 / params->detailLevel;

				if (params->perspectiveType == params::perspEquirectangular) distThresh *= 0.5;

				if (params->advancedQuality)
				{
					if (distThresh > params->detailSizeMax) distThresh = params->detailSizeMax;
					if (distThresh < params->detailSizeMin) distThresh = params->detailSizeMin;
				}

				// a point placed exactly in the camera would give a zero threshold, which
				// would also disable the smooth-combination cutoffs; fall back to DE_thresh
				if (!(distThresh > 0.0)) distThresh = params->DEThresh;

				sDistanceOut distanceOut;
				const sDistanceIn distanceIn(row.point, distThresh, false);

				const double dist = CalculateDistance(
					*params, *fractals, distanceIn, &distanceOut, renderData.get(), &objectStack);

				row.distance = dist;
				row.iters = distanceOut.iters;
				row.objectId = distanceOut.objectId;
				row.inside = dist <= distThresh;
			}
		});
	return true;
}

// formats the results of rows [begin, end) into one UTF-8 CSV block; every
// output row keeps exactly 8 columns, invalid input rows are echoed with the
// result columns left empty
static QByteArray formatCsvBlock(const std::vector<sDistanceQueryRow> &rows, size_t begin,
	size_t end, const QLocale &locale, const sLocaleParser &parser)
{
	QByteArray block;
	block.reserve((end - begin) * 64);
	for (size_t i = begin; i < end; ++i)
	{
		const sDistanceQueryRow &row = rows[i];

		// echo the input columns, cut or padded to exactly four fields
		QString line;
		if (row.fieldCount > 4)
		{
			const QStringList fields = row.rawLine.split(';');
			for (int col = 0; col < 4; ++col)
			{
				if (col > 0) line += ';';
				line += fields[col].trimmed();
			}
		}
		else
		{
			line = row.rawLine;
			for (int col = row.fieldCount; col < 4; ++col)
				line += ';';
		}

		if (row.valid)
		{
			// the numbers go through the same fast path as the parser; formatNumber
			// per row would repeat the (cheap but mutex-guarded) cache lookup here
			line += ';';
			QString distanceText;
			if (parser.fastOk)
			{
				distanceText = QLocale::c().toString(row.distance, 'g', 15);
				if (parser.decimalPoint != QLatin1Char('.'))
					distanceText.replace(QLatin1Char('.'), parser.decimalPoint);
			}
			else
			{
				distanceText = locale.toString(row.distance, 'g', 15);
			}
			line += distanceText;
			line += ';';
			line += parser.fastOk ? QString::number(row.iters) : locale.toString(row.iters);
			line += ';';
			line += parser.fastOk ? QString::number(row.objectId) : locale.toString(row.objectId);
			line += ';';
			line += (row.inside ? '1' : '0');
		}
		else
		{
			line += ";;;;";
		}
		line += '\n';
		block += line.toUtf8();
	}
	return block;
}

bool cDistancePointsExport::Process(QString *errorMessage)
{
	const QLocale locale = QLocale::system();
	QElapsedTimer phaseTimer;
	phaseTimer.start();

	std::vector<sDistanceQueryRow> rows;
	QStringList warnings;
	if (!ParseInputCsv(inputFile, locale, &rows, &warnings, errorMessage)) return false;
	const qint64 parseMs = phaseTimer.restart();

	QTextStream out(stdout);
	for (const QString &warning : warnings)
		out << QObject::tr("Warning: %1").arg(warning) << "\n";

	// in still mode the frame column is meaningless; warn once and query everything
	// against the scene as loaded (frame 0 of the grouping)
	bool frameColumnUsed = false;
	for (sDistanceQueryRow &row : rows)
	{
		if (mode == enumDistanceMode::stillMode) row.frame = 0;
		if (row.valid && row.hasFrame) frameColumnUsed = true;
		if (row.valid && row.frame < 0)
		{
			if (errorMessage)
				*errorMessage = QObject::tr("negative frame number %1 in the points file").arg(row.frame);
			return false;
		}
	}
	if (mode == enumDistanceMode::stillMode && frameColumnUsed)
		out << QObject::tr("Warning: still mode ignores the frame column; using the scene as loaded")
				<< "\n";

	// group the rows by frame, ascending; the scene is rebuilt only once per frame
	std::map<int, std::vector<size_t>> rowsByFrame;
	bool anyValid = false;
	for (size_t i = 0; i < rows.size(); i++)
	{
		if (!rows[i].valid) continue;
		anyValid = true;
		rowsByFrame[rows[i].frame].push_back(i);
	}
	if (!anyValid)
	{
		if (errorMessage) *errorMessage = QObject::tr("No valid point rows found in %1").arg(inputFile);
		return false;
	}

	// clone the containers so the global scene state is not modified by the frame
	// interpolation (same approach as CalculateCameraPath())
	auto par = std::make_shared<cParameterContainer>();
	*par = *gPar;
	auto fractalPar = std::make_shared<cFractalContainer>();
	*fractalPar = *gParFractal;

	if (mode == enumDistanceMode::keyframeMode)
	{
		keyframes->UpdateFramesIndexesTable();
		keyframes->ClearMorphCache();
		// the sound-driven parameters (AnimBySound) are modulated inside
		// InterpolateSingleParameter, but only after the audio curves are computed;
		// do the same preparation as cKeyframeAnimation::RenderKeyframes() before
		// its frame loop, otherwise getAnimation() returns 0 everywhere
		keyframes->RefreshAllAudioTracks(par);
	}

	cProgressText progressText;
	progressText.ResetTimer();
	const size_t totalPoints = rows.size();
	size_t processedPoints = 0;

	for (const auto &entry : rowsByFrame)
	{
		const int frame = mode == enumDistanceMode::stillMode ? 0 : entry.first;

		QString frameError;
		if (!applyAnimationFrame(frame, par, fractalPar, &frameError))
		{
			if (errorMessage) *errorMessage = frameError;
			return false;
		}

		if (!computeFrame(entry.second, &rows, par, fractalPar, errorMessage)) return false;

		processedPoints += entry.second.size();
		const double percentDone = double(processedPoints) / double(totalPoints);
		const QString statusText =
			" - " + QObject::tr("Processing frame %1 (%2 points)").arg(frame).arg(entry.second.size());
		emit updateProgressAndStatus(QObject::tr("Distance Points Export") + statusText,
			progressText.getText(percentDone), percentDone);
	}
	const qint64 computeMs = phaseTimer.restart();

	// write the result CSV: input fields echoed first, then the computed columns;
	// invalid rows keep their place with empty result columns
	QFile file(outputFile);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Text | QIODevice::Truncate))
	{
		if (errorMessage)
			*errorMessage = QObject::tr("Cannot write the output file: %1").arg(file.errorString());
		return false;
	}

	const QString modeText = mode == enumDistanceMode::keyframeMode ? "keyframe"
													 : mode == enumDistanceMode::flightMode ? "flight"
																																	: "still";
	QByteArray header;
	header += "# Mandelbulber distance points export\n";
	header += ("# scene: " + systemData.lastSettingsFile + " mode: " + modeText + "\n").toUtf8();
	header += "# distance: estimated distance to the surface (raw DE value, double precision)\n";
	header += "# inside: 1 when distance <= the renderer surface threshold for that point\n";
	header += "x;y;z;frame;distance;iters;object_id;inside\n";
	file.write(header);

	// the per-row number formatting is the other half of the I/O cost, so it is
	// chunked through the same pool; the blocks are appended in row order by the
	// main thread, keeping the file identical to the sequential version
	const sLocaleParser &parser = localeParserFor(locale);
	const size_t numBlocks = (rows.size() + kFormatChunkRows - 1) / kFormatChunkRows;
	std::vector<QByteArray> blocks(numBlocks);
	runChunks(numBlocks, 1,
		[&](size_t begin, size_t end)
		{
			for (size_t b = begin; b < end; ++b)
			{
				blocks[b] = formatCsvBlock(rows, b * kFormatChunkRows,
					qMin<size_t>((b + 1) * kFormatChunkRows, rows.size()), locale, parser);
			}
		});
	for (const QByteArray &block : blocks)
		file.write(block);
	const qint64 writeMs = phaseTimer.elapsed();

	if (qEnvironmentVariableIsSet("MB_DISTANCE_PHASES"))
		fprintf(stderr,
			"[phases] rows=%zu parse=%lldms compute=%lldms format+write=%lldms threads=%d\n", rows.size(),
			(long long)parseMs, (long long)computeMs, (long long)writeMs, workerCount());

	file.close();
	if (file.error() != QFileDevice::NoError)
	{
		if (errorMessage) *errorMessage = file.errorString();
		return false;
	}

	WriteLogString("DistancePointsExport: wrote results to", outputFile, 2);
	emit updateProgressAndStatus(
		QObject::tr("Distance Points Export finished"), progressText.getText(1.0), 1.0);
	emit finished();
	return true;
}
