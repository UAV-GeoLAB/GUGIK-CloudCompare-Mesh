#pragma once

#include "GugikCsv.h"

// CCCoreLib
#include <CCGeom.h>

class ccMesh;
class ccPolyline;

namespace gugik
{
	//! Builds the tile index: one mesh, 2 triangles per tile (tile i = triangles 2i and 2i+1),
	//! coloured by score (blue 0 -> green 33 -> yellow 67 -> red 100) with a colour scale legend.
	/** Tiles are drawn slightly inset so that the gaps show the tile edges.
	    Coordinates are stored relative to the global shift (local = global + shift).
	    \return nullptr if out of memory
	**/
	ccMesh* CreateTileIndexMesh( const QVector<TileRecord>& tiles, const CCVector3d& globalShift );

	//! Tile index triangle -> tile index
	inline int TileFromTriangle( unsigned triangleIndex )
	{
		return static_cast<int>( triangleIndex / 2 );
	}

	//! Closed outline of a tile's bounding box (to highlight the selected tile)
	ccPolyline* CreateTileOutline( const TileRecord& tile, const CCVector3d& globalShift );
} // namespace gugik
