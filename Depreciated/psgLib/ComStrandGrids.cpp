// These functions of GirderLibraryEntry filled the COM strand grids. CStrandModelBuilder in BridgeAgent replaces them.
// This file isn't compiled.

void GirderLibraryEntry::ConfigureStraightStrandGrid(Float64 HgStart,Float64 HgEnd,IStrandGrid* pStartGrid,IStrandGrid* pEndGrid) const
{
   // need to break local data structures into IPoints
   CComPtr<IPoint2dCollection> startPoints, endPoints;
   startPoints.CoCreateInstance(CLSID_Point2dCollection);
   endPoints.CoCreateInstance(CLSID_Point2dCollection);

   ConstStraightStrandIterator iter(m_StraightStrands.begin());
   ConstStraightStrandIterator end(m_StraightStrands.end());
   for ( ; iter != end; iter++ )
   {
      const StraightStrandLocation& strandLocation = *iter; // located up from the bottom of the girder

      CComPtr<IPoint2d> startPoint, endPoint;
      startPoint.CoCreateInstance(CLSID_Point2d);
      endPoint.CoCreateInstance(CLSID_Point2d);

      // Adjust Y elevation so that the strand point is in Girder Section Coordinates (0,0 at top center of girder)
      startPoint->Move(strandLocation.m_Xstart,strandLocation.m_Ystart-HgStart);
      startPoints->Add(startPoint);

      endPoint->Move(strandLocation.m_Xend,strandLocation.m_Yend-HgEnd);
      endPoints->Add(endPoint);
   }

   pStartGrid->ClearGridPoints();
   pStartGrid->AddGridPoints(startPoints);

   pEndGrid->ClearGridPoints();
   pEndGrid->AddGridPoints(endPoints);
}

void GirderLibraryEntry::ConfigureHarpedStrandGrids(Float64 HgStart,Float64 HgHP1,Float64 HgHP2,Float64 HgEnd,IStrandGrid* pEndGridAtStart, IStrandGrid* pHPGridAtStart, IStrandGrid* pHPGridAtEnd, IStrandGrid* pEndGridAtEnd) const
{
   // need to break local data structures into IPoints
   CComPtr<IPoint2dCollection> start_pts, hp1_pts, hp2_pts, end_pts;
   end_pts.CoCreateInstance(CLSID_Point2dCollection);
   start_pts.CoCreateInstance(CLSID_Point2dCollection);
   hp1_pts.CoCreateInstance(CLSID_Point2dCollection);
   hp2_pts.CoCreateInstance(CLSID_Point2dCollection);

   ConstHarpedStrandIterator iter(m_HarpedStrands.begin());
   ConstHarpedStrandIterator end(m_HarpedStrands.end());
   for ( ; iter != end; iter++ )
   {
      const HarpedStrandLocation& strandLocation = *iter;

      CComPtr<IPoint2d> start_point, hp1_point, hp2_point, end_point;
      start_point.CoCreateInstance(CLSID_Point2d);
      hp1_point.CoCreateInstance(CLSID_Point2d);
      hp2_point.CoCreateInstance(CLSID_Point2d);
      end_point.CoCreateInstance(CLSID_Point2d);

      // Adjust Y elevation so that the strand point is in Girder Section Coordinates (0,0 at top center of girder)

      // assume harped points are used at the ends as well
      start_point->Move(strandLocation.m_Xhp,strandLocation.m_Yhp-HgStart);
      hp1_point->Move(strandLocation.m_Xhp,strandLocation.m_Yhp-HgHP1);
      hp2_point->Move(strandLocation.m_Xhp,strandLocation.m_Yhp-HgHP2);
      end_point->Move(strandLocation.m_Xhp,strandLocation.m_Yhp-HgEnd);

      hp1_pts->Add(hp1_point);
      hp2_pts->Add(hp2_point);

      if (m_AdjustableStrandType==pgsTypes::asHarped && m_bUseDifferentHarpedGridAtEnds)
      {
         // different points are used at the end of the girder
         start_point->Move(strandLocation.m_Xstart,strandLocation.m_Ystart-HgStart);
         end_point->Move(strandLocation.m_Xend,strandLocation.m_Yend-HgEnd);
      }

      start_pts->Add(start_point);
      end_pts->Add(end_point);
   }

   pEndGridAtStart->ClearGridPoints();
   pEndGridAtStart->AddGridPoints(start_pts);

   pHPGridAtStart->ClearGridPoints();
   pHPGridAtStart->AddGridPoints(hp1_pts);

   pHPGridAtEnd->ClearGridPoints();
   pHPGridAtEnd->AddGridPoints(hp2_pts);

   pEndGridAtEnd->ClearGridPoints();
   pEndGridAtEnd->AddGridPoints(end_pts);
}

void GirderLibraryEntry::ConfigureTemporaryStrandGrid(Float64 HgStart,Float64 HgEnd,IStrandGrid* pStartGrid,IStrandGrid* pEndGrid) const
{
   // need to break local data structures into IPoints
   CComPtr<IPoint2dCollection> startPoints, endPoints;
   startPoints.CoCreateInstance(CLSID_Point2dCollection);
   endPoints.CoCreateInstance(CLSID_Point2dCollection);

   ConstStraightStrandIterator iter(m_TemporaryStrands.begin());
   ConstStraightStrandIterator end(m_TemporaryStrands.end());
   for ( ; iter != end; iter++ )
   {
      const StraightStrandLocation& strandLocation = *iter;

      CComPtr<IPoint2d> startPoint, endPoint;
      startPoint.CoCreateInstance(CLSID_Point2d);
      endPoint.CoCreateInstance(CLSID_Point2d);

      // Adjust Y elevation so that the strand point is in Girder Section Coordinates (0,0 at top center of girder)
      startPoint->Move(strandLocation.m_Xstart,strandLocation.m_Ystart-HgStart);
      startPoints->Add(startPoint);

      endPoint->Move(strandLocation.m_Xend,strandLocation.m_Yend-HgEnd);
      endPoints->Add(endPoint);
   }

   pStartGrid->ClearGridPoints();
   pStartGrid->AddGridPoints(startPoints);

   pEndGrid->ClearGridPoints();
   pEndGrid->AddGridPoints(endPoints);
}
