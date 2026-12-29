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

#include <PsgLib\Keys.h>
#include <System\Flags.h>

#include <IFace/RatingSpecification.h>

#define EVT_PROJECTPROPERTIES    0x0001
#define EVT_EXPOSURECONDITION    0x0004
#define EVT_CLIMATECONDITION     0x0002
#define EVT_RELHUMIDITY          0x0008
#define EVT_BRIDGE               0x0010
#define EVT_SPECIFICATION        0x0020
#define EVT_LIBRARYCONFLICT      0x0040
#define EVT_LOADMODIFIER         0x0080
#define EVT_GIRDERFAMILY         0x0100
#define EVT_LIVELOAD             0x0200
#define EVT_LIVELOADNAME         0x0400
#define EVT_ANALYSISTYPE         0x0800
#define EVT_RATING_SPECIFICATION 0x1000
#define EVT_CONSTRUCTIONLOAD     0x2000
#define EVT_LOSSPARAMETERS       0x4000




// The events. EventSinkManager::Fire calls every receiver, also when one of them fails, which is an error in the program: a receiver only
// discards its results or marks them out of date, and calculates later, when somebody asks. If a receiver fails, nobody knows which of
// its results are old, so Fire ends with XShutDown: the user can save, and the program closes.
// The receivers don't implement IInvalidateAll. It would call the function that has just failed.

//////////////////////////////////////////////////////////////////////////////
// CProxyIProjectPropertiesEventSink
template <class T>
class CProxyIProjectPropertiesEventSink : public WBFL::EAF::EventSinkManager<IProjectPropertiesEventSink>
{
public:

//IProjectPropertiesEventSink : IUnknown
public:
	void Fire_ProjectPropertiesChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_PROJECTPROPERTIES);
         return;
      }

      this->Fire(_T("OnProjectPropertiesChanged"), &IProjectPropertiesEventSink::OnProjectPropertiesChanged);
	}
};

//////////////////////////////////////////////////////////////////////////////
// CProxyIEnvironmentEventSink
template <class T>
class CProxyIEnvironmentEventSink : public WBFL::EAF::EventSinkManager<IEnvironmentEventSink>
{
public:

//IEnvironmentEventSink : IUnknown
public:
	void Fire_ExposureConditionChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_EXPOSURECONDITION);
         return;
      }

      this->Fire(_T("OnExposureConditionChanged"), &IEnvironmentEventSink::OnExposureConditionChanged);
	}

	void Fire_ClimateConditionChanged()
	{
		T* pT = (T*)this;

		if (0 < pT->m_EventHoldCount)
		{
			WBFL::System::SetFlags(pT->m_PendingEvents, EVT_CLIMATECONDITION);
			return;
		}

      this->Fire(_T("OnClimateConditionChanged"), &IEnvironmentEventSink::OnClimateConditionChanged);
	}

	void Fire_RelHumidityChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_RELHUMIDITY);
         return;
      }

      this->Fire(_T("OnRelHumidityChanged"), &IEnvironmentEventSink::OnRelHumidityChanged);
	}
};


//////////////////////////////////////////////////////////////////////////////
// CProxyIBridgeDescriptionEventSink
template <class T>
class CProxyIBridgeDescriptionEventSink : public WBFL::EAF::EventSinkManager<IBridgeDescriptionEventSink>
{
public:

public:
	void Fire_BridgeChanged(CBridgeChangedHint* pHint = nullptr)
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_BRIDGE);
         pT->m_PendingBridgeChangedHints.emplace_back(pHint);
         return;
      }

      const std::unique_ptr<CBridgeChangedHint> hint(pHint); // this function owns it

      // An edit that is committed has done this already (CEditableProject::CompleteEdit). Nothing may change the data after that
      if (!pT->m_Edits.IsFiringEvents() && pT->m_Specification.pEntry->GetPrestressLossCriteria().LossMethod != PrestressLossCriteria::LossMethodType::TIME_STEP)
      {
         pT->CreatePrecastGirderBridgeTimelineEvents();
      }

      pT->ValidateBridgeModel();

      this->Fire(_T("OnBridgeChanged"), &IBridgeDescriptionEventSink::OnBridgeChanged, pHint);
	}

	void Fire_GirderFamilyChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_GIRDERFAMILY);
         return;
      }

      this->Fire(_T("OnGirderFamilyChanged"), &IBridgeDescriptionEventSink::OnGirderFamilyChanged);
	}

   void Fire_GirderChanged(const CGirderKey& girderKey,Uint32 lHint)
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         std::map<CGirderKey,Uint32>::iterator found( pT->m_PendingEventsHash.find(girderKey) );
         if ( found != pT->m_PendingEventsHash.end() )
         {
            // there is already an event pending for this girder... add the new hints to it
            std::pair<CGirderKey,Uint32> value = *found;
            WBFL::System::SetFlags(value.second, lHint);
            pT->m_PendingEventsHash.erase(found);
            pT->m_PendingEventsHash.insert( std::make_pair( value.first, value.second ) );
         }
         else
         {
            pT->m_PendingEventsHash.insert( std::make_pair(girderKey,lHint) );
         }
         return;
      }

      this->Fire(_T("OnGirderChanged"), &IBridgeDescriptionEventSink::OnGirderChanged, girderKey,lHint);
	}

   void Fire_ConstructionLoadChanged()
   {
		T* pT = (T*)this;
      
      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_CONSTRUCTIONLOAD);
         return;
      }

      this->Fire(_T("OnConstructionLoadChanged"), &IBridgeDescriptionEventSink::OnConstructionLoadChanged);
   }

	void Fire_LiveLoadChanged()
	{
		T* pT = (T*)this;
      
      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_LIVELOAD);
         return;
      }

      this->Fire(_T("OnLiveLoadChanged"), &IBridgeDescriptionEventSink::OnLiveLoadChanged);
	}


	void Fire_LiveLoadNameChanged(LPCTSTR strOldName,LPCTSTR strNewName)
	{
		T* pT = (T*)this;
      
      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_LIVELOADNAME);
         return;
      }

      this->Fire(_T("OnLiveLoadNameChanged"), &IBridgeDescriptionEventSink::OnLiveLoadNameChanged, strOldName,strNewName);
	}
};


//////////////////////////////////////////////////////////////////////////////
// CProxyISpecificationEventSink
template <class T>
class CProxyISpecificationEventSink : public WBFL::EAF::EventSinkManager<ISpecificationEventSink>
{
public:

//ISpecificationEventSink : IUnknown
public:
	void Fire_SpecificationChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_SPECIFICATION);
         return;
      }

      this->Fire(_T("OnSpecificationChanged"), &ISpecificationEventSink::OnSpecificationChanged);
	}

   void Fire_AnalysisTypeChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_ANALYSISTYPE);
         return;
      }

      this->Fire(_T("OnAnalysisTypeChanged"), &ISpecificationEventSink::OnAnalysisTypeChanged);
	}
};


//////////////////////////////////////////////////////////////////////////////
// CProxyIRatingSpecificationEventSink
template <class T>
class CProxyIRatingSpecificationEventSink : public WBFL::EAF::EventSinkManager<IRatingSpecificationEventSink>
{
public:

//IRatingSpecificationEventSink : IUnknown
public:

	void Fire_RatingSpecificationChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_RATING_SPECIFICATION);
         return;
      }

      this->Fire(_T("OnRatingSpecificationChanged"), &IRatingSpecificationEventSink::OnRatingSpecificationChanged);
	}
};

//////////////////////////////////////////////////////////////////////////////
// CProxyILibraryConflictEventSink
template <class T>
class CProxyILibraryConflictEventSink : public WBFL::EAF::EventSinkManager<ILibraryConflictEventSink>
{
public:

//ILibraryConflictGuiEventSink : IUnknown
public:
   void Fire_OnLibraryConflictResolved()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_LIBRARYCONFLICT);
         return;
      }

      this->Fire(_T("OnLibraryConflictResolved"), &ILibraryConflictEventSink::OnLibraryConflictResolved);
	}
};

//////////////////////////////////////////////////////////////////////////////
// CProxyILoadModifiersEventSink
template <class T>
class CProxyILoadModifiersEventSink : public WBFL::EAF::EventSinkManager<ILoadModifiersEventSink>
{
public:

//IEnvironmentEventSink : IUnknown
public:
	void Fire_LoadModifiersChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_LOADMODIFIER);
         return;
      }

      this->Fire(_T("OnLoadModifiersChanged"), &ILoadModifiersEventSink::OnLoadModifiersChanged);
	}
};

//////////////////////////////////////////////////////////////////////////////
// CProxyIEventsEventSink
template <class T>
class CProxyIEventsEventSink : public WBFL::EAF::EventSinkManager<IEventsSink>
{
public:

//IEventsSink : IUnknown
public:
	void Fire_OnHoldEvents()
	{
		T* pT = (T*)this;

      this->Fire(_T("OnHoldEvents"), &IEventsSink::OnHoldEvents);
	}

	void Fire_OnFirePendingEvents()
	{
		T* pT = (T*)this;

      this->Fire(_T("OnFirePendingEvents"), &IEventsSink::OnFirePendingEvents);
	}

	void Fire_OnCancelPendingEvents()
	{
		T* pT = (T*)this;

      this->Fire(_T("OnCancelPendingEvents"), &IEventsSink::OnCancelPendingEvents);
	}
};


//////////////////////////////////////////////////////////////////////////////
// CProxyILossParametersEventSink
template <class T>
class CProxyILossParametersEventSink : public WBFL::EAF::EventSinkManager<ILossParametersEventSink>
{
public:

//ILossParametersEventSink : IUnknown
public:
	void Fire_OnLossParametersChanged()
	{
		T* pT = (T*)this;

      if ( 0 < pT->m_EventHoldCount )
      {
         WBFL::System::SetFlags(pT->m_PendingEvents,EVT_LOSSPARAMETERS);
         return;
      }

      this->Fire(_T("OnLossParametersChanged"), &ILossParametersEventSink::OnLossParametersChanged);
	}
};
