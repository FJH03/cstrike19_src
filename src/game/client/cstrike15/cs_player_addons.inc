void C_CSPlayer::CreateAddonModel( int i )
{
	COMPILE_TIME_ASSERT( ARRAYSIZE( g_AddonInfo ) == NUM_ADDON_BITS );
	COMPILE_TIME_ASSERT( ARRAYSIZE( g_ClientSideAddons ) == NUM_CLIENTSIDE_ADDON_BITS );
	COMPILE_TIME_ASSERT( NUM_ADDON_BITS + NUM_CLIENTSIDE_ADDON_BITS < 32 );

	if ( i < 0 || i >= NUM_ADDON_BITS + NUM_CLIENTSIDE_ADDON_BITS )
		return;

	const CAddonInfo *pAddonInfo = i < NUM_ADDON_BITS
		? &g_AddonInfo[i] : &g_ClientSideAddons[i - NUM_ADDON_BITS];
	const int nAddonBit = 1 << i;
	const char *pszModel = pAddonInfo->m_pModelName;
	const char *pszAddonLocation = NULL;
	CWeaponCSBase *pWeapon = NULL;

	if ( nAddonBit == ADDON_PISTOL2 && pAddonInfo->m_pHolsterName && !( m_iAddonBits & ADDON_PISTOL ) )
	{
		pszModel = pAddonInfo->m_pHolsterName;
	}
	else if ( nAddonBit == ADDON_MASK )
	{
		pszModel = GetHalloweenMaskModelAddon( this );
	}
	else if ( pAddonInfo->m_pWeaponClassName )
	{
		for ( int n = 0; n < WeaponCount(); ++n )
		{
			CWeaponCSBase *pCandidate = dynamic_cast<CWeaponCSBase *>( GetWeapon( n ) );
			if ( pCandidate && FClassnameIs( pCandidate, pAddonInfo->m_pWeaponClassName ) )
			{
				pWeapon = pCandidate;
				break;
			}
		}

		if ( !pWeapon )
			return;
	}
	else if ( !pszModel && ( nAddonBit == ADDON_PRIMARY || nAddonBit == ADDON_PISTOL ) )
	{
		const CEconItemDefinition *pTaserDefinition = GetItemSchema()->GetItemDefinitionByName( "weapon_taser" );
		for ( int n = 0; n < WeaponCount(); ++n )
		{
			CWeaponCSBase *pCandidate = dynamic_cast<CWeaponCSBase *>( GetWeapon( n ) );
			const CEconItemView *pItem = pCandidate ? pCandidate->GetEconItemView() : NULL;
			const CEconItemDefinition *pDefinition = pItem && pItem->IsValid() ? pItem->GetStaticData() : NULL;
			if ( !pDefinition )
				continue;

			const bool bTaser = pTaserDefinition && pDefinition == pTaserDefinition;
			const bool bMatches = nAddonBit == ADDON_PRIMARY ? IsPrimaryWeapon( pItem ) : ( IsSecondaryWeapon( pItem ) || bTaser );
			if ( !bMatches )
				continue;

			pWeapon = pCandidate;
			if ( !bTaser )
				break;
		}

		if ( !pWeapon )
			return;
	}

	if ( pWeapon )
	{
		const CEconItemView *pItem = pWeapon->GetEconItemView();
		if ( !pItem || !pItem->IsValid() || !pItem->GetStaticData() )
			return;

		const CCSWeaponInfo &weaponInfo = pWeapon->GetCSWpnData();
		pszModel = m_bUseNewAnimstate && m_PlayerAnimStateCSGO
			? weaponInfo.GetWorldDroppedModel( pItem ) : weaponInfo.GetWorldModel( pItem );
		if ( !pszModel || !pszModel[0] )
			pszModel = weaponInfo.GetAddonModel( pItem );
		pszAddonLocation = weaponInfo.GetAddonLocation( pItem );
	}

	if ( !pszModel || !pszModel[0] )
	{
		DevWarning( "Warning: invalid model name for holstered weapon.\n" );
		return;
	}

	C_BaseAnimating *pAttachmentParent = this;
	int nAttachment = -1;
	C_BaseEntity *pWearableEntity = GetWearable();
	C_BaseAnimating *pWearable = pWearableEntity ? pWearableEntity->GetBaseAnimating() : NULL;
	if ( pWearable && pWearable->ShouldDraw() )
	{
		if ( pszAddonLocation && pszAddonLocation[0] )
			nAttachment = pWearable->LookupAttachment( pszAddonLocation );
		if ( nAttachment <= 0 )
			nAttachment = pWearable->LookupAttachment( pAddonInfo->m_pAttachmentName );
		if ( nAttachment > 0 )
			pAttachmentParent = pWearable;
	}

	if ( nAttachment <= 0 )
	{
		if ( pszAddonLocation && pszAddonLocation[0] )
			nAttachment = LookupAttachment( pszAddonLocation );
		if ( nAttachment <= 0 )
			nAttachment = LookupAttachment( pAddonInfo->m_pAttachmentName );
	}

	if ( nAttachment <= 0 )
	{
		DevWarning( "Warning: could not find valid attachment for holstered weapon.\n" );
		return;
	}

	C_PlayerAddonModel *pEnt = new C_PlayerAddonModel;
	if ( !pEnt )
		return;
	if ( !pEnt->InitializeAsClientEntity( pszModel, false ) )
	{
		DevWarning( "Warning: couldn't init holstered weapon [%s].\n", pszModel );
		pEnt->Release();
		return;
	}

	if ( pEnt->ComputeTranslucencyType() != RENDERABLE_IS_OPAQUE && pEnt->GetModel() )
		DevWarning( "Addon model is using translucency: %s\n", pszModel );

	CAddonModel &addon = m_AddonModels[m_AddonModels.AddToTail()];
	addon.m_hEnt = pEnt;
	addon.m_iAddon = i;
	addon.m_iAttachmentPoint = nAttachment;

	if ( pWeapon )
	{
		pEnt->ClearCustomMaterials();
		for ( int n = 0; n < pWeapon->GetCustomMaterialCount(); ++n )
			pEnt->SetCustomMaterial( pWeapon->GetCustomMaterial( n ), n );
		pWeapon->ApplyThirdPersonStickers( pEnt );

		if ( pWeapon->HasDetachableSilencer() )
			pEnt->SetBodygroup( pEnt->FindBodygroupByName( "silencer" ), pWeapon->IsSilenced() ? 0 : 1 );

		extern ConVar sv_holiday_mode;
		if ( CSGameRules() && !CSGameRules()->IsPlayingSurvival() && !CSGameRules()->IsPlayingAnyCompetitiveStrictRuleset()
			&& pWeapon->m_iszName == AllocPooledString( "weapon_c4" ) && sv_holiday_mode.GetInt() == 2 )
			pEnt->SetBodygroup( 2, 1 );

		pEnt->SetBodygroupPreset( "holstered" );
	}

	Vector vecLocalOrigin( 0, 0, 0 );
	QAngle angLocalAngles( 0, 0, 0 );
	const int nHolsterAttachment = pEnt->LookupAttachment( "weapon_holster_center" );
	if ( nHolsterAttachment > 0 )
	{
		matrix3x4_t holsterToLocal;
		if ( pEnt->GetAttachmentLocal( nHolsterAttachment, holsterToLocal ) )
		{
			matrix3x4_t localToHolster;
			MatrixInvert( holsterToLocal, localToHolster );
			MatrixAngles( localToHolster, angLocalAngles );
			MatrixGetColumn( localToHolster, 3, vecLocalOrigin );
		}
	}

	pEnt->SetLocalOrigin( vecLocalOrigin );
	pEnt->SetLocalAngles( angLocalAngles );
	if ( i < NUM_ADDON_BITS || nAddonBit == ADDON_CLIENTSIDE_ASSASSINATION_TARGET )
		pEnt->SetParent( pAttachmentParent, nAttachment );
	else
		pEnt->FollowEntity( pAttachmentParent, true );
	pEnt->SetLocalOrigin( vecLocalOrigin );
	pEnt->SetLocalAngles( angLocalAngles );
	pEnt->SetCollisionGroup( COLLISION_GROUP_NONE );
	pEnt->SetUseParentLightingOrigin( true );
	pEnt->SetMoveType( MOVETYPE_NONE );
	pEnt->SetAllowFastPath( false );

	if ( IsPlayer() && IsLocalPlayer() )
	{
		pEnt->SetSolid( SOLID_NONE );
		pEnt->RemoveEFlags( EFL_USE_PARTITION_WHEN_NOT_SOLID );
	}
}
