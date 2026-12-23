#include "LocalModel.hpp"

#include "3DModel.hpp"
#include "3DModelPiece.hpp"
#include "3DModelDefs.hpp"
#include "Sim/Objects/SolidObjectDef.h"
#include "System/Misc/TracyDefs.h"

CR_BIND(LocalModel, )
CR_REG_METADATA(LocalModel, (
	CR_MEMBER(pieces),

	CR_MEMBER(boundingVolume),
	CR_IGNORED(luaMaterialData),
	CR_IGNORED(pieceHistory),
	CR_IGNORED(pieceBounds),
	CR_IGNORED(excludeBegin),
	CR_IGNORED(excludeEnd),
	CR_MEMBER(needsBoundariesRecalc)
))

/** ****************************************************************************************************
 * LocalModel
 */

void LocalModel::DrawPieces() const
{
	RECOIL_DETAILED_TRACY_ZONE;
	for (const auto& p : pieces) {
		p.Draw();
	}
}

void LocalModel::DrawPiecesLOD(uint32_t lod) const
{
	RECOIL_DETAILED_TRACY_ZONE;
	if (!luaMaterialData.ValidLOD(lod))
		return;

	for (const auto& p: pieces) {
		p.DrawLOD(lod);
	}
}

void LocalModel::SetLODCount(uint32_t lodCount)
{
	RECOIL_DETAILED_TRACY_ZONE;
	assert(Initialized());

	luaMaterialData.SetLODCount(lodCount);
	pieces[0].SetLODCount(lodCount);
}


void LocalModel::SetModel(const S3DModel* model, bool initialize, const SolidObjectDef* def)
{
	RECOIL_DETAILED_TRACY_ZONE;
	// make sure we do not get called for trees, etc
	assert(model != nullptr);
	assert(model->numPieces >= 1);

	pieceHistory.Reset(model->numPieces);
	pieceBounds.Reset(model->numPieces, def != nullptr && def->usePieceBoundsCache);

	excludeBegin = excludeEnd = 0;
	if (def != nullptr && !def->drawBoundsExcludeSubtree.empty()) {
		const size_t first = model->FindPieceOffset(def->drawBoundsExcludeSubtree);
		if (first > 0 && first < size_t(model->numPieces)) {
			// Each model subtree occupies a contiguous span. Resolve it once
			// from the original model, independent of script piece numbering.
			size_t end = first + 1;
			for (size_t i = first; i < end; ++i)
				end += model->GetPiece(i)->children.size();

			// Invalid names and empty remaining geometry keep the full box.
			for (size_t i = 0; i < size_t(model->numPieces); ++i) {
				if (i >= first && i < end)
					continue;
				if (!model->GetPiece(i)->HasGeometryData())
					continue;

				excludeBegin = static_cast<uint32_t>(first);
				excludeEnd = static_cast<uint32_t>(end);
				break;
			}
		}
	}

	if (!initialize) {
		assert(pieces.size() == model->numPieces);

		// Preserve the saved pair until the next tick, then settle all pieces
		// once. The transient history mask is not stored in a savegame.
		for (size_t n = 0; n < pieces.size(); n++) {
			S3DModelPiece* omp = model->GetPiece(n);

			pieces[n].original = omp;
			pieceHistory.Mark(static_cast<uint32_t>(n));
		}

		pieces[0].UpdateChildTransformRec(true);
		UpdateBoundingVolume();
		return;
	}

	assert(pieces.empty());

	pieces.clear();
	pieces.reserve(model->numPieces);

	CreateLocalModelPieces(model->GetRootPiece());

	// must recursively update matrices here too: for features
	// LocalModel::Update is never called, but they might have
	// baked piece rotations (in the case of .dae)
	pieces[0].UpdateChildTransformRec(false);

	for (auto& piece : pieces) {
		piece.SavePrevModelSpaceTransform();
	}

	UpdateBoundingVolume();

	assert(pieces.size() == model->numPieces);
}

LocalModelPiece* LocalModel::CreateLocalModelPieces(const S3DModelPiece* mpParent)
{
	RECOIL_DETAILED_TRACY_ZONE;
	LocalModelPiece* lmpChild = nullptr;

	// construct an LMP(mp) in-place
	pieces.emplace_back(mpParent);
	LocalModelPiece* lmpParent = &pieces.back();

	lmpParent->SetLModelPieceIndex(pieces.size() - 1);
	lmpParent->SetScriptPieceIndex(pieces.size() - 1);
	lmpParent->SetLocalModel(this);

	// the mapping is 1:1 for Lua scripts, but not necessarily for COB
	// CobInstance::MapScriptToModelPieces does the remapping (if any)
	assert(lmpParent->GetLModelPieceIndex() == lmpParent->GetScriptPieceIndex());

	for (const S3DModelPiece* mpChild: mpParent->children) {
		lmpChild = CreateLocalModelPieces(mpChild);
		lmpChild->SetParent(lmpParent);
		lmpParent->AddChild(lmpChild);
	}

	return lmpParent;
}


void LocalModel::UpdateDirtyPieceTransforms()
{
	// Walk the model itself, since COB scripts can omit pieces or reorder them.
	const Transform identity{};
	pieceHistory.VisitPending([this, &identity](uint32_t index) {
		auto& piece = pieces[index];
		// A query may already have resolved the transform since SetDirty.
		if (!piece.GetDirty())
			return;

		// Model order normally visits parents first. SetUnitPieceParent can
		// move a child ahead of its new parent, so resolve that chain on demand.
		const auto* parent = piece.parent;
		const auto& parentTransform = parent ? parent->GetModelSpaceTransform() : identity;
		piece.SetDirtyRaw(false);
		piece.SetWasUpdatedRaw(true);
		piece.UpdatePieceSpaceTransform();
		piece.UpdateModelSpaceTransform(parentTransform);
	});
}

void LocalModel::SavePrevPieceTransforms()
{
	pieceHistory.Consume([this](uint32_t index) {
		pieces[index].SavePrevModelSpaceTransform();
	});
}

void LocalModel::UpdateBoundingVolume()
{
	ZoneScoped;

	const auto bounds = pieceBounds.Update(pieces.size(), [this](size_t begin, size_t end) {
		PieceBoundsCache::Box box;
		for (size_t i = begin; i < end; ++i) {
			if (i >= excludeBegin && i < excludeEnd)
				continue;

			const auto& lmPiece = pieces[i];
			const auto& tra = lmPiece.GetModelSpaceTransform();
			const S3DModelPiece* piece = lmPiece.original;

			// skip empty pieces or bounds will not be sensible
			if (!piece->HasGeometryData())
				continue;

			// transform only the corners of the piece's bounding-box
			const float3 pMins = piece->mins;
			const float3 pMaxs = piece->maxs;
			const float3 verts[8] = {
				// bottom
				float3(pMins.x,  pMins.y,  pMins.z),
				float3(pMaxs.x,  pMins.y,  pMins.z),
				float3(pMaxs.x,  pMins.y,  pMaxs.z),
				float3(pMins.x,  pMins.y,  pMaxs.z),
				// top
				float3(pMins.x,  pMaxs.y,  pMins.z),
				float3(pMaxs.x,  pMaxs.y,  pMins.z),
				float3(pMaxs.x,  pMaxs.y,  pMaxs.z),
				float3(pMins.x,  pMaxs.y,  pMaxs.z),
			};

			for (const float3& v: verts) {
				const float3 vertex = tra * v;

				box.mins = float3::min(box.mins, vertex);
				box.maxs = float3::max(box.maxs, vertex);
			}
		}
		return box;
	});

	// note: offset is relative to object->pos
	boundingVolume.InitBox(bounds.maxs - bounds.mins, (bounds.maxs + bounds.mins) * 0.5f);

	needsBoundariesRecalc = false;
}