#include "workspace/TileIndexLayer.h"

#include "GugikCsv.h"

// qCC_db
#include <ccColorScale.h>
#include <ccColorScalesManager.h>
#include <ccMesh.h>
#include <ccPointCloud.h>
#include <ccPolyline.h>
#include <ccScalarField.h>

#include <QColor>

#include <algorithm>

namespace
{
	//! Fraction of the tile size left empty on each side, so tile edges stay visible
	constexpr double c_insetRatio = 0.025;

	//! Height of the selected-tile outline above the index mesh (z = 0)
	constexpr double c_outlineZ = 1.0;

	//! Default scale of the index: CloudCompare's relative "Blue > Green > Yellow > Red", so the
	//! colours stretch from the lowest to the highest score of the CSV. The absolute
	//! "GUGiK Score (absolute)" scale (plugin settings) can be chosen in the Properties instead.
	ccColorScale::Shared ScoreColorScale()
	{
		if ( ccColorScale::Shared scale = ccColorScalesManager::GetDefaultScale( ccColorScalesManager::BGYR ) )
		{
			return scale;
		}
		// not in the manager (shouldn't happen): same steps, relative
		ccColorScale::Shared scale = ccColorScale::Create( QStringLiteral( "Blue>Green>Yellow>Red" ) );
		scale->insert( ccColorScaleElement( 0.0, Qt::blue ), false );
		scale->insert( ccColorScaleElement( 1.0 / 3.0, Qt::green ), false );
		scale->insert( ccColorScaleElement( 2.0 / 3.0, Qt::yellow ), false );
		scale->insert( ccColorScaleElement( 1.0, Qt::red ), false );
		scale->update();
		return scale;
	}

	CCVector3 ToLocal( double x, double y, double z, const CCVector3d& globalShift )
	{
		// CloudCompare convention: global = local - shift
		return CCVector3( static_cast<PointCoordinateType>( x + globalShift.x ),
		                  static_cast<PointCoordinateType>( y + globalShift.y ),
		                  static_cast<PointCoordinateType>( z + globalShift.z ) );
	}
} // namespace

ccMesh* gugik::CreateTileIndexMesh( const QVector<TileRecord>& tiles, const CCVector3d& globalShift )
{
	const unsigned tileCount = static_cast<unsigned>( tiles.size() );

	// --- Vertices: 4 per tile (no sharing, so each tile has its own score colour) -------------
	ccPointCloud* vertices = new ccPointCloud( QStringLiteral( "Vertices" ) );
	if ( !vertices->reserve( 4 * tileCount ) )
	{
		delete vertices;
		return nullptr;
	}
	vertices->setGlobalShift( globalShift );

	for ( const TileRecord& tile : tiles )
	{
		const double inset = c_insetRatio * std::min( tile.xMax - tile.xMin, tile.yMax - tile.yMin );
		const double x0    = tile.xMin + inset;
		const double x1    = tile.xMax - inset;
		const double y0    = tile.yMin + inset;
		const double y1    = tile.yMax - inset;

		vertices->addPoint( ToLocal( x0, y0, 0.0, globalShift ) );
		vertices->addPoint( ToLocal( x1, y0, 0.0, globalShift ) );
		vertices->addPoint( ToLocal( x1, y1, 0.0, globalShift ) );
		vertices->addPoint( ToLocal( x0, y1, 0.0, globalShift ) );
	}

	// --- Score scalar field ---------------------------------------------------------------
	const int sfIndex = vertices->addScalarField( "Score" ); // sized to the cloud
	if ( sfIndex < 0 )
	{
		delete vertices;
		return nullptr;
	}
#if GUGIK_CC_VERSION >= 21400
	// 2.14: a shared pointer; the cloud keeps the field alive
	ccScalarField* scoreField = static_cast<ccScalarField*>( vertices->getScalarField( sfIndex ).get() );
#else
	ccScalarField* scoreField = static_cast<ccScalarField*>( vertices->getScalarField( sfIndex ) );
#endif
	for ( unsigned t = 0; t < tileCount; ++t )
	{
		const ScalarType score = static_cast<ScalarType>( tiles[static_cast<int>( t )].score );
		for ( unsigned v = 0; v < 4; ++v )
		{
			scoreField->setValue( 4 * t + v, score );
		}
	}
	scoreField->computeMinAndMax();
	scoreField->setColorScale( ScoreColorScale() );
	vertices->setCurrentDisplayedScalarField( sfIndex );
	vertices->showSF( true );
	vertices->showSFColorsScale( true );

	// --- Mesh: 2 triangles per tile (counter-clockwise seen from the top) ---------------------
	ccMesh* mesh = new ccMesh( vertices );
	mesh->setName( QStringLiteral( "GUGIK tile index" ) );
	if ( !mesh->reserve( 2 * static_cast<size_t>( tileCount ) ) )
	{
		delete mesh;
		delete vertices;
		return nullptr;
	}
	for ( unsigned t = 0; t < tileCount; ++t )
	{
		const unsigned first = 4 * t;
		mesh->addTriangle( first, first + 1, first + 2 ); // triangle 2t
		mesh->addTriangle( first, first + 2, first + 3 ); // triangle 2t + 1
	}

	// The vertices are only data for the mesh: keep them out of display and picking
	mesh->addChild( vertices );
	vertices->setEnabled( false );
	vertices->setLocked( true );

	mesh->showSF( true );
	mesh->showNormals( false );
	return mesh;
}

ccPolyline* gugik::CreateTileOutline( const TileRecord& tile, const CCVector3d& globalShift )
{
	ccPointCloud* vertices = new ccPointCloud( QStringLiteral( "Vertices" ) );
	if ( !vertices->reserve( 4 ) )
	{
		delete vertices;
		return nullptr;
	}
	vertices->setGlobalShift( globalShift ); // set before creating the polyline, which copies it
	vertices->addPoint( ToLocal( tile.xMin, tile.yMin, c_outlineZ, globalShift ) );
	vertices->addPoint( ToLocal( tile.xMax, tile.yMin, c_outlineZ, globalShift ) );
	vertices->addPoint( ToLocal( tile.xMax, tile.yMax, c_outlineZ, globalShift ) );
	vertices->addPoint( ToLocal( tile.xMin, tile.yMax, c_outlineZ, globalShift ) );

	ccPolyline* outline = new ccPolyline( vertices );
	if ( !outline->reserve( 4 ) )
	{
		delete outline;
		delete vertices;
		return nullptr;
	}
	for ( unsigned i = 0; i < 4; ++i )
	{
		outline->addPointIndex( i );
	}
	outline->setClosed( true );
	outline->setName( QStringLiteral( "GUGIK selected tile: %1" ).arg( TileBaseName( tile ) ) );
	outline->setColor( ccColor::magentaRGB );
	outline->showColors( true );
	outline->setWidth( 3 );

	outline->addChild( vertices );
	vertices->setEnabled( false );
	vertices->setLocked( true );
	return outline;
}
