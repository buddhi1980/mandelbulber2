/*
 * hybrid_fractal_sequences.cpp
 *
 *  Created on: 24 gru 2025
 *      Author: krzysztof
 */

#include "hybrid_fractal_sequences.h"

#include <QSet>
#include <QDebug>

#include "formula/definition/all_fractal_list.hpp"
#include "fractal.h"
#include "fractal_container.hpp"
#include "object_node_type.h"
#include "parameters.hpp"
#include "objects_tree.h"

using namespace fractal;

cHybridFractalSequences::cHybridFractalSequences()
{
	// TODO Auto-generated constructor stub
}

// Sets hybridSequenceIndex of the node that owns a sequence: the standalone fractal node
// given by its position (nodeIndex >= 0), or the hybrid node looked up by its tree id.
// A negative sequenceIndex marks a node without a usable sequence.
static void setNodeSequenceIndex(std::vector<cObjectsTree::sNodeDataForRendering> &nodes,
	int nodeIndex, int hybridNodeId, int sequenceIndex)
{
	if (nodeIndex >= 0 && nodeIndex < static_cast<int>(nodes.size()))
	{
		nodes[nodeIndex].hybridSequenceIndex = sequenceIndex;
		return;
	}
	for (cObjectsTree::sNodeDataForRendering &n : nodes)
	{
		if (n.id == hybridNodeId)
		{
			n.hybridSequenceIndex = sequenceIndex;
			return;
		}
	}
}

void cHybridFractalSequences::CreateSequences(std::shared_ptr<const cParameterContainer> generalPar,
	std::shared_ptr<const cFractalContainer> fractPar,
	std::vector<cObjectsTree::sNodeDataForRendering> &nodes)
{
	objectsNodes = nodes;
	PrepareData(generalPar, fractPar);

	// create sequences based on objects tree

	bool hybridNodeEntered = false;
	std::vector<int> formulaIndices;
	int levelOfHybrid = -1;
	int hybridNodeId = -1;
	const int nodesCount = static_cast<int>(objectsNodes.size());

	for (int nodeIndex = 0; nodeIndex < nodesCount; nodeIndex++)
	{
		const cObjectsTree::sNodeDataForRendering &node = objectsNodes[nodeIndex];

		if (node.type == enumNodeType::hybrid)
		{
			hybridNodeEntered = true;
			formulaIndices.clear();
			levelOfHybrid = node.level;
			hybridNodeId = node.id;
		}

		if (node.type == enumNodeType::fractal && hybridNodeEntered)
		{
			formulaIndices.push_back(node.userObjectId);
		}

		// checking if it is the last node of hybrid sequence
		bool endOfHybridNode = false;
		if (hybridNodeEntered)
		{
			// checking next node
			if (nodeIndex + 1 < nodesCount)
			{
				const cObjectsTree::sNodeDataForRendering &nextNode = objectsNodes[nodeIndex + 1];
				// end hybrid if next node is at the same level as hybrid (sibling fractal)
				// or if next node is not a fractal and its level is less or equal to hybrid level
				if (nextNode.type == enumNodeType::fractal && nextNode.level == levelOfHybrid)
				{
					endOfHybridNode = true;
				}
				else
				{
					endOfHybridNode =
						nextNode.type != enumNodeType::fractal && nextNode.level <= levelOfHybrid;
				}
			}
			else
			{
				// Last node: end hybrid if still inside
				endOfHybridNode = true;
			}
		}

		bool singleFractal = node.type == enumNodeType::fractal && !hybridNodeEntered;

		if (singleFractal)
		{
			formulaIndices.push_back(node.userObjectId);
		}

		if (endOfHybridNode || singleFractal)
		{
			// Skip creating sequences for empty formula collections
			if (formulaIndices.empty() && !singleFractal)
			{
				// Mark the hybrid node as not having a valid sequence
				setNodeSequenceIndex(objectsNodes, -1, hybridNodeId, -1);
				hybridNodeEntered = false;
				formulaIndices.clear();
				levelOfHybrid = -1;
				continue;
			}

			// creating sequence for collected formula indices
			sSequence sequence;
			int sequenceOwnerId = hybridNodeEntered ? hybridNodeId : -1;
			sequence = CreateSequence(
				sequence, generalPar, formulaIndices, singleFractal, nodeIndex, sequenceOwnerId);

			if (singleFractal)
			{
				sequence.internalObjectId = node.internalObjectId;
			}
			else
			{
				// Find the hybrid node to get its internalObjectId
				int hid = -1;
				for (const auto &n : objectsNodes)
				{
					if (n.id == sequenceOwnerId)
					{
						hid = n.internalObjectId;
						break;
					}
				}
				sequence.internalObjectId = hid;
			}

			sequences.push_back(sequence);

			// Publish the index of the sequence that was really created. cObjectsTree numbers
			// hybrid and standalone fractal nodes while walking the tree; a hybrid that ends up
			// without formulas produces no sequence at all, which would shift every following
			// index and make nodes reference a wrong or non-existing sequence (GetSequence()
			// then returns nullptr and the object silently disappears / shading gets invalid
			// data). Here the numbering is derived from sequences.size(), so it always matches.
			setNodeSequenceIndex(objectsNodes, singleFractal ? nodeIndex : -1, hybridNodeId,
				static_cast<int>(sequences.size()) - 1);

			hybridNodeEntered = false;
			formulaIndices.clear();
			levelOfHybrid = -1;
		}
	}

	// Hand the corrected sequence indexes back to the caller: the same node list is used by
	// the CPU distance traversal and by the OpenCL buffer builder, and both resolve
	// hybridSequenceIndex against this object's sequences.
	nodes = objectsNodes;

	// DebugOutput();
}

void cHybridFractalSequences::PrepareData(std::shared_ptr<const cParameterContainer> generalPar,
	std::shared_ptr<const cFractalContainer> fractPar)
{
	// general parameters are not needed for the fractal map construction
	Q_UNUSED(generalPar);
	// getting used fractal object indices
	QSet<int> usedFractalObjectIndices;
	for (const cObjectsTree::sNodeDataForRendering &node : objectsNodes)
	{
		if (node.type == enumNodeType::fractal)
		{
			usedFractalObjectIndices.insert(node.userObjectId);
		}
	}

	// creating fractals map
	for (int objectId : usedFractalObjectIndices)
	{
		// Find the node data for this objectId (kept for possible future use, formula now
		// comes from the per-fractal container)
		[[maybe_unused]] const cObjectsTree::sNodeDataForRendering *nodeData = nullptr;
		for (const auto &node : objectsNodes)
		{
			if (node.userObjectId == objectId)
			{
				nodeData = &node;
				break;
			}
		}

		sFractal fractal(fractPar->at(objectId - 1));
		fractalsMap.insert(objectId, fractal);
		formulaDEMap.insert(objectId, GetFormulaDE(fractal.formula, fractPar->at(objectId - 1)));
		// formula is now read from the per-fractal container in sFractal constructor
	}
}

void cHybridFractalSequences::CollectSequenceData(
	const std::shared_ptr<const cParameterContainer> &generalPar,
	const std::vector<int> &formulaIndices, bool singleFractal, bool isHybrid, int firstNodeIndex,
	int hybridNodeId, sSequence &seq)
{
	double maxBailout = 0.0;
	bool useDefaultBailout = generalPar->Get<bool>("use_default_bailout");
	double commonBailout = generalPar->Get<double>("bailout");
	int numberOfRealFormulas = 0;
	for (int objectId : formulaIndices)
	{
		if (fractalsMap[objectId].formula != fractal::none) numberOfRealFormulas++;
	}
	// collecting data for fractals within the sequence
	for (size_t i = 0; i < formulaIndices.size(); i++)
	{
		int objectId = formulaIndices[i];
		fractal::enumFractalFormula formula = fractalsMap[objectId].formula;
		int indexOnFractalList = GetIndexOnFractalList(formula);
		cAbstractFractal *fractalObject = newFractalList[indexOnFractalList];
		seq.fractData[i].fractalFormulaObject = fractalObject;
		// read per-fractal settings from sFractal fields (moved from generalPar indexed params)
		seq.fractData[i].formulaIterations = fractalsMap[objectId].formulaIterations;
		seq.fractData[i].formulaWeight = fractalsMap[objectId].formulaWeight;
		seq.fractData[i].formulaStartIteration = fractalsMap[objectId].formulaStartIteration;
		seq.fractData[i].formulaStopIteration = fractalsMap[objectId].formulaStopIteration;
		seq.fractData[i].checkForBailout = fractalsMap[objectId].checkForBailout;
		if (singleFractal) seq.fractData[i].checkForBailout = true;
		seq.fractData[i].fractalParameters = fractalsMap[objectId];
		seq.fractData[i].objectId = objectId;

		// decide if use addition of C constant
		bool addc = false;
		if (fractalObject->getCpixelAddition() == fractal::cpixelAlreadyHas)
		{
			addc = false;
		}
		else
		{
			addc = !fractalsMap[objectId].dontAddCConstant;
			if (fractalObject->getCpixelAddition() == fractal::cpixelDisabledByDefault) addc = !addc;
		}
		seq.fractData[i].addCConstant = addc;
		// default bailout or global one
		if (useDefaultBailout)
		{
			if (isHybrid)
				maxBailout = qMax(maxBailout, fractalObject->getDefaultBailout());
			else
				seq.fractData[i].bailout = fractalObject->getDefaultBailout();
		}
		else
		{
			seq.fractData[i].bailout = commonBailout;
		}
		// Julia parameters - for single fractal read from per-fractal sFractal fields
		if (singleFractal)
		{
			cObjectsTree::sNodeDataForRendering &node = objectsNodes[firstNodeIndex];
			seq.juliaEnabled = node.juliaMode;
			seq.juliaConstant = node.juliaConstant;
			seq.constantMultiplier = node.fractalConstantMultiplier;
			seq.initialWAxis = node.initialWAxis;
			seq.formulaMaxiter = node.formulaMaxiter;
		}

		fractal::enumDEFunctionType deFunctionType = formulaDEMap[objectId].functionType;
		if (formula == fractal::custom && numberOfRealFormulas == 1)
		{
			// the function selected in the settings of the rendering engine has priority (issue #1193),
			// with more formulas it doesn't tell which one it belongs to
			const auto selectedDEFunction =
				fractal::enumDEFunctionType(generalPar->Get<int>("delta_DE_function"));
			if (selectedDEFunction != fractal::preferredDEFunction) deFunctionType = selectedDEFunction;
		}

		if (deFunctionType == fractal::pseudoKleinianDEFunction
				|| deFunctionType == fractal::josKleinianDEFunction)
		{
			seq.fractData[i].useAdditionalBailoutCond = true;
		}
	}
	// common bailout for all hybrid components
	if (isHybrid && useDefaultBailout)
	{
		for (size_t i = 0; i < formulaIndices.size(); i++)
		{
			seq.fractData[i].bailout = maxBailout;
		}
	}

	if (isHybrid)
	{
		// Find the hybrid parent node to get shared julia params
		const cObjectsTree::sNodeDataForRendering *hybridNode = nullptr;
		for (const auto &node : objectsNodes)
		{
			if (node.id == hybridNodeId)
			{
				hybridNode = &node;
				break;
			}
		}

		if (hybridNode)
		{
			seq.juliaEnabled = hybridNode->juliaMode;
			seq.juliaConstant = hybridNode->juliaConstant;
			seq.constantMultiplier = hybridNode->fractalConstantMultiplier;
			seq.initialWAxis = hybridNode->initialWAxis;
			seq.formulaMaxiter = hybridNode->formulaMaxiter;
		}
	}

	// For single (non-hybrid) fractals, derive the coloring function from the formula object.
	// The coloringFunction field drives the CalculateColorIndex switch for non-hybrid sequences;
	// without this, colorIndex is always 0 and the fractal renders as a solid flat colour.
	if (!isHybrid && !seq.fractData.empty() && seq.fractData[0].fractalFormulaObject != nullptr)
	{
		seq.coloringFunction = seq.fractData[0].fractalFormulaObject->getColoringFunction();
	}
}

cHybridFractalSequences::sSequence cHybridFractalSequences::CreateSequence(sSequence seq,
	std::shared_ptr<const cParameterContainer> generalPar, std::vector<int> formulaIndices,
	bool singleFractal, int firstNodeIndex, int hybridNodeId)
{
	bool isHybrid = !singleFractal;
	seq.isHybrid = isHybrid;

	seq.fractData.resize(formulaIndices.size());

	if (formulaIndices.empty())
	{
		seq.length = 0;
		seq.numberOfFractalsInTheSequence = 0;
		return seq;
	}

	int numberOfFormulas = int(formulaIndices.size());
	seq.numberOfFractalsInTheSequence = numberOfFormulas;

	int fractalNoInSeqnece = 0;
	int counter = 0;

	CollectSequenceData(
		generalPar, formulaIndices, singleFractal, isHybrid, firstNodeIndex, hybridNodeId, seq);

	// The iteration-to-formula table must cover the longest possible render loop: up to
	// formulaMaxiter * 5 iterations (threshold iteration mode on CPU and OpenCL, the
	// OpenCL coloring pass uses formulaMaxiter * 4). This mirrors the old cNineFractals
	// behavior where the table was always maxN * 5 entries long, so iterations past the
	// last valid formula range do not fall into engine-dependent fallbacks: the tail
	// repeats the last active formula, identically on CPU and OpenCL. If formulas return
	// into their iteration range at a later index, the normal range search resumes there.
	// seq.length keeps the meaning of "valid sequence end" (first index where no formula
	// was in range) because it is used as the iteration limit by the nebula code.
	seq.length = seq.formulaMaxiter;
	seq.tableLength = qMax(1, seq.formulaMaxiter) * 5;
	seq.seqence.assign(seq.tableLength, 0);

	// generating the sequence
	bool sequenceEnded = false;
	bool anyMatched = false;
	int lastMatchedFractalNo = 0;
	int tailNo = -1;
	const int formulasNum = static_cast<int>(seq.fractData.size());
	// old cNineFractals used 9 formula slots and the unused ones contained the 'none'
	// formula; after all real formulas left their iteration ranges, the wrapping search
	// kept landing on the following slots one by one (running real formulas out of their
	// range) until it hit a 'none' slot, which terminated the orbit. With the compact
	// formula list this is reproduced by cycling slots lastMatched+1 ... end-of-list and
	// marking the rest of the table with -1 (processed as the old 'none' fallback).
	// With 9 or more real formulas there were no 'none' slots in the old code, so the
	// search just keeps cycling the compact list forever (no termination marker).
	const bool hasNoneSlots = formulasNum < 9;

	for (int i = 0; i < seq.tableLength; i++)
	{
		counter++;

		int searchRepeatCount = 0;
		// skipping 'none' formulas and formulas out of iteration range
		// NOTE: objectId and the formula bounds must be re-evaluated after each increment of
		// fractalNoInSeqnece, so they are read directly from the indexed containers here rather
		// than captured into pre-loop variables that would remain frozen on the original formula.
		while ((fractalsMap[formulaIndices[fractalNoInSeqnece]].formula == fractal::none
						 || ((i < seq.fractData[fractalNoInSeqnece].formulaStartIteration
									 || i > seq.fractData[fractalNoInSeqnece].formulaStopIteration

									 )
								 && isHybrid))
					 && searchRepeatCount < static_cast<int>(seq.fractData.size()))
		{
			fractalNoInSeqnece++;

			// wrapping fractal number in sequence: the legacy repeat_from wrap-around slot is
			// no longer supported here, old files get equivalent per-formula iteration ranges
			// assigned during migration (see MigrateRepeatFromToIterationRanges in settings.cpp)
			if (fractalNoInSeqnece >= static_cast<int>(seq.fractData.size())) fractalNoInSeqnece = 0;
			searchRepeatCount++;
		}

		// all formulas are 'none' or out of range for this iteration: emulate the old
		// 9-slot search wrap (see hasNoneSlots comment) and remember the first such
		// index as the end of the valid sequence (nebula iteration limit)
		if (searchRepeatCount >= formulasNum)
		{
			if (!sequenceEnded)
			{
				sequenceEnded = true;
				seq.length = i;
			}
			if (hasNoneSlots)
			{
				if (tailNo < 0) tailNo = anyMatched ? lastMatchedFractalNo + 1 : fractalNoInSeqnece;
				if (tailNo < formulasNum)
				{
					seq.seqence[i] = tailNo;
					if (counter >= seq.fractData[tailNo].formulaIterations)
					{
						counter = 0;
						tailNo++;
					}
				}
				else
				{
					// the old search landed on an empty ('none') slot
					seq.seqence[i] = -1;
				}
			}
			else
			{
				// no 'none' slots existed in the old code: keep cycling real formulas
				seq.seqence[i] = fractalNoInSeqnece;
				if (counter >= seq.fractData[fractalNoInSeqnece].formulaIterations)
				{
					counter = 0;
					fractalNoInSeqnece++;
					if (fractalNoInSeqnece >= formulasNum) fractalNoInSeqnece = 0;
				}
			}
			continue;
		}

		tailNo = -1;

		const sFractalData &seqData = seq.fractData[fractalNoInSeqnece];

		seq.seqence[i] = fractalNoInSeqnece;
		lastMatchedFractalNo = fractalNoInSeqnece;
		anyMatched = true;

		// advancing to next fractal in sequence if needed
		if (counter >= seqData.formulaIterations)
		{
			counter = 0;
			fractalNoInSeqnece++;
			if (fractalNoInSeqnece >= static_cast<int>(seq.fractData.size())) fractalNoInSeqnece = 0;
		}
	}

	bool forceDeltaDE =
		fractal::enumDEMethod(generalPar->Get<int>("delta_DE_method")) == fractal::forceDeltaDEMethod;

	bool forceAnalyticDE =
		fractal::enumDEMethod(generalPar->Get<int>("delta_DE_method")) == fractal::forceAnalyticDE;

	fractal::enumDEFunctionType optimizedDEType = fractal::withoutDEFunction;

	if (isHybrid)
	{
		seq.DEType = fractal::analyticDEType;

		// A formula which gets no turn has no influence on the distance estimation. The rest of the
		// table is needed for the distance only in the iteration threshold mode.
		const int usedLength = generalPar->Get<bool>("iteration_threshold_mode")
														 ? seq.tableLength
														 : qBound(1, seq.formulaMaxiter, seq.tableLength);
		std::vector<bool> isUsed(numberOfFormulas, false);
		bool anyUsed = false;
		for (int i = 0; i < usedLength; i++)
		{
			const int f = seq.seqence[i];
			if (f < 0 || fractalsMap[formulaIndices[f]].formula == fractal::none) continue;
			isUsed[f] = true;
			anyUsed = true;
		}
		if (!anyUsed) isUsed.assign(numberOfFormulas, true);

		if (fractal::enumDEFunctionType(generalPar->Get<int>("delta_DE_function"))
				== fractal::preferredDEFunction)
		{
			// finding preferred delta DE function

			// table to check the which DE type is the most popular
			int DEFunctionCount[fractal::numberOfDEFunctions + 1];
			for (int i = 1; i <= fractal::numberOfDEFunctions; i++)
				DEFunctionCount[i] = 0;

			for (int f = 0; f < numberOfFormulas; f++)
			{
				if (!isUsed[f]) continue;

				fractal::enumFractalFormula formula = fractalsMap[formulaIndices[f]].formula;
				int index = GetIndexOnFractalList(formula);

				// looking for the best DE function for DeltaDE mode

				// count usage of DE functions
				fractal::enumDEFunctionType DEFunction = formulaDEMap[formulaIndices[f]].functionType;
				if (DEFunction != fractal::withoutDEFunction)
				{
					DEFunctionCount[DEFunction] += seq.fractData[f].formulaIterations;
				}

				// looking if it's possible to use analyticDEType
				if (!forceDeltaDE && newFractalList[index]->getInternalId() != fractal::none)
				{
					if (optimizedDEType == fractal::withoutDEFunction)
					{
						optimizedDEType = DEFunction;
					}

					if (!forceAnalyticDE && formulaDEMap[formulaIndices[f]].type == fractal::deltaDEType)
					{
						seq.DEType = fractal::deltaDEType;
						forceDeltaDE = true;
					}
				}
			} // next f

			// checking if used dIFS formula
			if (DEFunctionCount[fractal::customDEFunction] > 0)
			{
				seq.DEFunctionType = fractal::customDEFunction;
			}
			else // use method which used in the highest iteration count
			{
				int maxCount = -1;
				for (int i = 1; i <= fractal::numberOfDEFunctions; i++)
				{
					if (DEFunctionCount[i] > maxCount)
					{
						maxCount = DEFunctionCount[i];
						seq.DEFunctionType = fractal::enumDEFunctionType(i);
					}
				}
			}
		} // endif preferredDEFunction
		else
		{
			seq.DEFunctionType = fractal::enumDEFunctionType(generalPar->Get<int>("delta_DE_function"));

			// if any fractal is delta DE type, then whole sequence is delta DE
			for (int f = 0; f < numberOfFormulas; f++)
			{
				if (!isUsed[f]) continue;

				if (formulaDEMap[formulaIndices[f]].type == fractal::deltaDEType)
				{
					seq.DEType = fractal::deltaDEType;
					break;
				}
			}
		}

		if (forceDeltaDE) seq.DEType = fractal::deltaDEType;
		if (forceAnalyticDE) seq.DEType = fractal::analyticDEType;
	}
	else // not hybrid
	{
		seq.DEType = formulaDEMap[formulaIndices[0]].type;
		seq.DEFunctionType = formulaDEMap[formulaIndices[0]].functionType;
		seq.DEAnalyticFunction = formulaDEMap[formulaIndices[0]].analyticFunction;

		if (forceDeltaDE) seq.DEType = fractal::deltaDEType;
		if (forceAnalyticDE) seq.DEType = fractal::analyticDEType;

		if (fractal::enumDEFunctionType(generalPar->Get<int>("delta_DE_function"))
				!= fractal::preferredDEFunction)
		{
			seq.DEFunctionType = fractal::enumDEFunctionType(generalPar->Get<int>("delta_DE_function"));

			seq.DEAnalyticFunction = GetAnalyticFunction(seq.DEFunctionType);
		}
	}
	//	for (int i = 0; i < std::min(50, seq.tableLength); i++)
	//	{
	//		qDebug() << "Sequence " << i << seq.seqence[i];
	//	}
	return seq;
}

fractal::enumDEAnalyticFunction cHybridFractalSequences::GetAnalyticFunction(
	fractal::enumDEFunctionType functionType)
{
	switch (functionType)
	{
		case fractal::logarithmicDEFunction: return fractal::analyticFunctionLogarithmic;
		case fractal::linearDEFunction: return fractal::analyticFunctionLinear;
		case fractal::pseudoKleinianDEFunction: return fractal::analyticFunctionPseudoKleinian;
		case fractal::josKleinianDEFunction: return fractal::analyticFunctionJosKleinian;
		case fractal::customDEFunction: return fractal::analyticFunctionCustomDE;
		case fractal::maxAxisDEFunction: return fractal::analyticFunctionMaxAxis;
		default: return fractal::analyticFunctionLinear;
	}
}

cHybridFractalSequences::sFormulaDE cHybridFractalSequences::GetFormulaDE(
	fractal::enumFractalFormula formula, std::shared_ptr<const cParameterContainer> fractalParams)
{
	const cAbstractFractal *fractalObject = newFractalList[GetIndexOnFractalListStatic(formula)];
	sFormulaDE formulaDE;
	formulaDE.type = fractalObject->getDeType();
	formulaDE.functionType = fractalObject->getDeFunctionType();
	formulaDE.analyticFunction = fractalObject->getDeAnalyticFunction();

	// the program can't know which distance estimation fits a custom formula, so it is chosen in
	// the editor of the formula, separately for every object
	if (formula == fractal::custom)
	{
		formulaDE.type = fractal::enumDEType(fractalParams->Get<int>("custom_formula_DE_type"));
		const fractal::enumDEFunctionType functionType =
			fractal::enumDEFunctionType(fractalParams->Get<int>("custom_formula_DE_function"));
		if (functionType != fractal::preferredDEFunction)
		{
			formulaDE.functionType = functionType;
			formulaDE.analyticFunction = GetAnalyticFunction(functionType);
		}
	}
	return formulaDE;
}

int cHybridFractalSequences::GetIndexOnFractalList(fractal::enumFractalFormula formula)
{
	return GetIndexOnFractalListStatic(formula);
}

int cHybridFractalSequences::GetIndexOnFractalListStatic(fractal::enumFractalFormula formula)
{
	for (int i = 0; i < newFractalList.size(); i++)
	{
		if (newFractalList[i]->getInternalId() == formula)
		{
			return i;
		}
	}
	return 0;
}

void cHybridFractalSequences::DebugOutput()
{
	for (size_t i = 0; i < sequences.size(); i++)
	{
		const sSequence &seq = sequences[i];
		qDebug() << "Sequence " << i << ": length=" << seq.length << ", tableLength=" << seq.tableLength
						 << ", isHybrid=" << seq.isHybrid << ", DEType=" << seq.DEType
						 << ", DEFunctionType=" << seq.DEFunctionType
						 << ", coloringFunction=" << seq.coloringFunction << "constantMultiplier"
						 << QString::fromStdString(seq.constantMultiplier.Debug()) << "juliaConstant"
						 << QString::fromStdString(seq.juliaConstant.Debug()) << "initialWAxis"
						 << seq.initialWAxis << "formulaMaxiter" << seq.formulaMaxiter;

		for (size_t f = 0; f < seq.fractData.size(); f++)
		{
			const sFractalData &data = seq.fractData[f];
			qDebug() << "  Fractal " << f << ": formulaIterations=" << data.formulaIterations
							 << ", formulaWeight=" << data.formulaWeight
							 << ", formulaStartIteration=" << data.formulaStartIteration
							 << ", formulaStopIteration=" << data.formulaStopIteration
							 << ", checkForBailout=" << data.checkForBailout
							 << ", addCConstant=" << data.addCConstant << ", bailout=" << data.bailout
							 << ", useAdditionalBailoutCond=" << data.useAdditionalBailoutCond;
		}
	}
}
