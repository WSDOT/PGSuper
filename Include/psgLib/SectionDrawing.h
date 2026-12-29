///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as 
// published by the Washington State Department of Transportation, 
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but 
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied 
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See 
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source 
// License along with this program; if not, write to the Washington 
// State Department of Transportation, Bridge and Structures Office, 
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail 
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////

#pragma once

#include <PsgLib/PsgLibLib.h>

namespace WBFL
{
   namespace Geometry { class Shape; }
   namespace Graphing { class PointMapper; }
}

/// @brief Pens and brushes for the cross section of a girder. The device context keeps its pen or brush where there is a nullptr.
struct SectionDrawingTools
{
   CPen* SolidPen{ nullptr };
   CBrush* SolidBrush{ nullptr };
   CPen* VoidPen{ nullptr };
   CBrush* VoidBrush{ nullptr };
};

/// @brief Draws a cross section with its voids
PSGLIBFUNC void DrawSection(CDC* pDC, const WBFL::Graphing::PointMapper& mapper, const WBFL::Geometry::Shape& shape, const SectionDrawingTools& tools = {});
