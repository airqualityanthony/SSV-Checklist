/****************************************************************************
  This file is part of Space Shuttle Vessel

  Checklist connector

  Replaces the Project Apollo - NASSP MFDConnector / PanelConnector pair.
  See ChecklistConnector.h.


  Space Shuttle Vessel is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.

  Space Shuttle Vessel is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with Space Shuttle Vessel; if not, write to the Free Software
  Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA

  See https://www.gnu.org/licenses/old-licenses/gpl-2.0.en.html or
  file SSV-LICENSE.txt for more details.

  **************************************************************************/
#include "ChecklistConnector.h"
#include "ChecklistController.h"
#include "../Atlantis.h"
#include "../vc/BasicSwitch.h"
#include "../vc/BasicRotarySwitch.h"
#include "../vc/CircuitBreaker.h"
#include <PanelGroup.h>
#include <set>
#include <cstdio>
#include <cstdlib>
#include <cstring>


namespace
{
	std::string Trim( const std::string &s )
	{
		const char *ws = " \t\r\n";
		size_t b = s.find_first_not_of( ws );
		if (b == std::string::npos) return "";
		size_t e = s.find_last_not_of( ws );
		return s.substr( b, e - b + 1 );
	}

	// log each missing item only once, so a bad name doesn't flood Orbiter.log
	void WarnMissing( const char *n )
	{
		static std::set<std::string> warned;
		if (warned.insert( n ).second)
			oapiWriteLogV( "(SSV_OV) [WARNING] Checklist: panel item \"%s\" not found", n );
	}
}


ChecklistConnector::ChecklistConnector()
	: sts( nullptr ), ctrl( nullptr )
{
}

ChecklistConnector::~ChecklistConnector()
{
}

void ChecklistConnector::Connect( Atlantis *vessel, ChecklistController *controller )
{
	sts = vessel;
	ctrl = controller;
}


// -------------------------------------------------------------------
// Panel side
// -------------------------------------------------------------------

vc::BasicVCComponent<Atlantis> *ChecklistConnector::FindComponent( const char *n )
{
	if (!sts || !n || !n[0]) return nullptr;

	std::string s( n );
	std::string panel;
	std::string id;
	size_t c = s.find( ':' );
	if (c == std::string::npos) id = Trim( s );
	else
	{
		panel = Trim( s.substr( 0, c ) );
		id = Trim( s.substr( c + 1 ) );
	}

	vc::PanelGroup<Atlantis> *groups[] = {
		sts->pgForward, sts->pgLeft, sts->pgCenter, sts->pgRight, sts->pgOverhead,
		sts->pgOverheadAft, sts->pgAftPort, sts->pgAft, sts->pgAftStbd };

	for (auto g : groups)
	{
		if (!g) continue;
		vc::BasicVCComponent<Atlantis> *p = g->FindComponent( panel, id );
		if (p) return p;
	}
	return nullptr;
}

bool ChecklistConnector::Exists( const char *n )
{
	return FindComponent( n ) != nullptr;
}

bool ChecklistConnector::SetFlashing( const char *n, bool flash )
{
	if (!n) return false;
	// TODO: visual cue on the component (NASSP flashes the switch / shows an arrow)
	if (flash) flashingItem = n;
	else if (flashingItem == n) flashingItem.clear();
	return true;
}

bool ChecklistConnector::GetFlashing( const char *n )
{
	return n && (flashingItem == n);
}

int ChecklistConnector::GetState( const char *n )
{
	vc::BasicVCComponent<Atlantis> *p = FindComponent( n );
	if (!p)
	{
		WarnMissing( n );
		return -1;
	}

	if (vc::BasicSwitch *sw = dynamic_cast<vc::BasicSwitch*>(p))
		return sw->GetPosition();
	if (vc::BasicRotarySwitch *rs = dynamic_cast<vc::BasicRotarySwitch*>(p))
		return rs->GetPosition();

	// anything else: derive from the state string
	char buf[64];
	if (!p->GetStateString( sizeof(buf), buf )) return -1;
	if (dynamic_cast<vc::CircuitBreaker*>(p))
		return (_stricmp( buf, "CLOSED" ) == 0) ? 1 : 0;
	if (buf[0] == '[') return atoi( buf + 1 );
	// thumbwheels/pushwheels report the digit itself ("5")
	if ((buf[0] >= '0') && (buf[0] <= '9') && (strspn( buf, "0123456789" ) == strlen( buf ))) return atoi( buf );
	return -1;
}

bool ChecklistConnector::GetStateString( const char *n, char *buffer, unsigned long len )
{
	vc::BasicVCComponent<Atlantis> *p = FindComponent( n );
	if (!p)
	{
		WarnMissing( n );
		return false;
	}
	if (vc::BasicSwitch *sw = dynamic_cast<vc::BasicSwitch*>(p))
	{
		// BasicSwitch::GetStateString() refuses for fully spring loaded switches
		if (!sw->GetStateString( len, buffer ))
			sprintf_s( buffer, len, "[%d]", sw->GetPosition() );
		return true;
	}
	return p->GetStateString( len, buffer );
}

bool ChecklistConnector::IsAtTarget( const char *n, int position, const char *positionText )
{
	if (positionText && positionText[0])
	{
		char buf[64];
		if (!GetStateString( n, buf, sizeof(buf) )) return false;
		if (_stricmp( buf, positionText ) == 0) return true;
		// allow "[n]" to match a labelled position too
		if (positionText[0] == '[') return GetState( n ) == atoi( positionText + 1 );
		return false;
	}
	return GetState( n ) == position;
}

bool ChecklistConnector::SetState( const char *n, int value, bool guard, bool hold )
{
	if (value < 0) return false;

	// Spring loaded (held) positions would be left latched by setting them
	// here, so those steps have to be done by hand.
	if (hold) return false;
	(void)guard;// SSV switch covers are separate components; list the cover as its own step

	vc::BasicVCComponent<Atlantis> *p = FindComponent( n );
	if (!p)
	{
		WarnMissing( n );
		return false;
	}

	char buf[16];
	sprintf_s( buf, sizeof(buf), "[%d]", value );

	if (vc::BasicSwitch *sw = dynamic_cast<vc::BasicSwitch*>(p))
	{
		if (value >= sw->GetNumPositions()) return false;
		if (sw->GetPosition() == value) return true;
		return sw->OnParseLine( buf );// calls OnPositionChange(): outputs, animation, sound
	}
	if (vc::BasicRotarySwitch *rs = dynamic_cast<vc::BasicRotarySwitch*>(p))
	{
		if (value >= rs->GetNumPositions()) return false;
		if (rs->GetPosition() == value) return true;
		if (!rs->OnParseLine( buf )) return false;
		rs->OnPositionChange( static_cast<unsigned short>(value) );// OnParseLine doesn't do this for rotaries
		return true;
	}

	// TODO: circuit breakers and other components need a public runtime setter
	// (CircuitBreaker::OnParseLine() doesn't move the animation).
	return false;
}

bool ChecklistConnector::SetStateText( const char *n, const char *text )
{
	if (!text || !text[0]) return false;
	vc::BasicVCComponent<Atlantis> *p = FindComponent( n );
	if (!p)
	{
		WarnMissing( n );
		return false;
	}

	if (IsAtTarget( n, -1, text )) return true;

	if (vc::BasicSwitch *sw = dynamic_cast<vc::BasicSwitch*>(p))
		return sw->OnParseLine( text );
	if (vc::BasicRotarySwitch *rs = dynamic_cast<vc::BasicRotarySwitch*>(p))
	{
		if (!rs->OnParseLine( text )) return false;
		rs->OnPositionChange( rs->GetPosition() );
		return true;
	}
	return false;// see SetState()
}


// -------------------------------------------------------------------
// Checklist side
// -------------------------------------------------------------------

bool ChecklistConnector::ChecklistAutocomplete( bool yesno )
{
	if (!ctrl) return false;
	ctrl->autoComplete( yesno );
	return true;
}

bool ChecklistConnector::ChecklistAutocomplete()
{
	return ctrl ? ctrl->autoComplete() : false;
}

ChecklistItem *ChecklistConnector::GetChecklistItem( int group, int index )
{
	return ctrl ? ctrl->getChecklistItem( group, index ) : nullptr;
}

std::vector<ChecklistGroup> *ChecklistConnector::GetChecklistList()
{
	return ctrl ? ctrl->getChecklistList() : nullptr;
}

bool ChecklistConnector::failChecklistItem( ChecklistItem *in )
{
	return ctrl ? ctrl->failChecklistItem( in ) : false;
}

bool ChecklistConnector::completeChecklistItem( ChecklistItem *in )
{
	return ctrl ? ctrl->completeChecklistItem( in ) : false;
}

bool ChecklistConnector::gotoChecklistItem( ChecklistItem *in )
{
	return ctrl ? ctrl->gotoChecklistItem( in ) : false;
}

bool ChecklistConnector::undoChecklistItem()
{
	return ctrl ? ctrl->undoChecklistItem() : false;
}

char *ChecklistConnector::checklistName()
{
	return ctrl ? ctrl->activeName() : nullptr;
}

bool ChecklistConnector::RetrieveChecklist( ChecklistContainer *input )
{
	return ctrl ? ctrl->retrieveChecklistContainer( input ) : false;
}

bool ChecklistConnector::GetChecklistFlashing()
{
	return ctrl ? ctrl->getFlashing() : false;
}

void ChecklistConnector::SetChecklistFlashing( bool f )
{
	if (ctrl) ctrl->setFlashing( f );
}

bool ChecklistConnector::GetAutoExecute()
{
	return ctrl ? ctrl->autoExecute() : false;
}

void ChecklistConnector::SetAutoExecute( bool autoExec )
{
	if (ctrl) ctrl->autoExecute( autoExec );
}

bool ChecklistConnector::GetVariable( int index, char *value )
{
	return ctrl ? ctrl->getVariable( index, value ) : false;
}

double ChecklistConnector::GetMET()
{
	if (ctrl && ctrl->isMissionTimeValid()) return ctrl->getMissionTime();// T-minus before liftoff
	return sts ? sts->GetMET() : 0.0;
}
