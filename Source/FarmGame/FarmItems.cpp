// Copyright Epic Games, Inc. All Rights Reserved.

#include "FarmItems.h"

namespace
{
	const FFarmItemDef ItemDefs[] =
	{
		{ FName("Rose"), TEXT("Gul"), 10, false, TEXT("Olgun gul. Sell kasasinda 10 paraya satilir; 3 tanesi atolyede bukete cevrilir.") },
		{ FName("Bouquet"), TEXT("Buket"), 35, false, TEXT("3 gulden yapilan buket. Sell kasasinda 35 paraya satilir.") },
		{ FName("RoseSeed"), TEXT("Gul Tohumu"), 0, true, TEXT("Gul tohumu. 1 ile sec, tarlana sol tikla ek.") },
		{ FName("Wood"), TEXT("Odun"), 0, false, TEXT("Agaclardan toplanan odun. Atolyede esya ve yukseltme uretir.") },
		{ FName("Stone"), TEXT("Tas"), 0, false, TEXT("Kayalardan toplanan tas. Cit, sandik ve fener icin gerekir.") },
		{ FName("WaterCan"), TEXT("Sulama Kabi"), 0, false, TEXT("Sulama kabi. Bitkiye bakip R ile sula; kuyudan suyunu doldur. Susuz bitki yavas buyur.") },
		{ FName("WheatSeed"), TEXT("Bugday Tohumu"), 0, true, TEXT("Bugday tohumu. Hotbar'dan sec, tarlana sol tikla ek. Ekince sulamayi unutma.") },
		{ FName("Wheat"), TEXT("Bugday"), 6, false, TEXT("Olgun bugday. Sell kasasinda 6 paraya satilir.") },
		{ FName("CornSeed"), TEXT("Misir Tohumu"), 0, true, TEXT("Misir tohumu. Hotbar'dan sec, tarlana sol tikla ek. Ekince sulamayi unutma.") },
		{ FName("Corn"), TEXT("Misir"), 9, false, TEXT("Olgun misir. Sell kasasinda 9 paraya satilir.") },
		{ FName("TomatoSeed"), TEXT("Domates Tohumu"), 0, true, TEXT("Domates tohumu. Hotbar'dan sec, tarlana sol tikla ek. Ekince sulamayi unutma.") },
		{ FName("Tomato"), TEXT("Domates"), 12, false, TEXT("Olgun domates. Sell kasasinda 12 paraya satilir; siparislerde cok aranir.") },
		{ FName("StrawberrySeed"), TEXT("Cilek Tohumu"), 0, true, TEXT("Cilek tohumu. Hotbar'dan sec, tarlana sol tikla ek. Ekince sulamayi unutma.") },
		{ FName("Strawberry"), TEXT("Cilek"), 16, false, TEXT("Olgun cilek. Sell kasasinda 16 paraya satilir.") },
		{ FName("PumpkinSeed"), TEXT("Kabak Tohumu"), 0, true, TEXT("Kabak tohumu. Hotbar'dan sec, tarlana sol tikla ek. Ekince sulamayi unutma.") },
		{ FName("Pumpkin"), TEXT("Kabak"), 22, false, TEXT("Olgun kabak. Sell kasasinda 22 paraya satilir.") },
		{ FName("SunflowerSeed"), TEXT("Aycicegi Tohumu"), 0, true, TEXT("Aycicegi tohumu. Hotbar'dan sec, tarlana sol tikla ek. Ekince sulamayi unutma.") },
		{ FName("Sunflower"), TEXT("Aycicegi"), 14, false, TEXT("Olgun aycicegi. Sell kasasinda 14 paraya satilir.") },
		{ FName("Table"), TEXT("Masa"), 0, false, TEXT("Yerlestirilebilir masa. 6 ile sec, sol tikla koy (dekor).") },
		{ FName("Chair"), TEXT("Sandalye"), 0, false, TEXT("Yerlestirilebilir sandalye. 7 ile sec, sol tikla koy (dekor).") },
		{ FName("Fence"), TEXT("Cit"), 0, false, TEXT("Yerlestirilebilir tek parca cit. 8 ile sec.") },
		{ FName("Crate"), TEXT("Sandik"), 0, false, TEXT("Sandik. Sol tik: envanterindeki urunleri koy (sulama kabi ve yapilar haric). Sag tik: geri al.") },
		{ FName("Lamp"), TEXT("Fener"), 0, false, TEXT("Fener. 0 ile sec, koy; sol tikla ac / kapat.") },
	};
}

const FFarmItemDef* FarmItems::Find(FName ItemId)
{
	for (const FFarmItemDef& Def : ItemDefs)
	{
		if (Def.Id == ItemId)
		{
			return &Def;
		}
	}
	return nullptr;
}

FString FarmItems::GetDisplayName(FName ItemId)
{
	const FFarmItemDef* Def = Find(ItemId);
	return Def ? FString(Def->Name) : ItemId.ToString();
}

int32 FarmItems::GetSellPrice(FName ItemId)
{
	const FFarmItemDef* Def = Find(ItemId);
	return Def ? Def->SellPrice : 0;
}

bool FarmItems::IsSeed(FName ItemId)
{
	const FFarmItemDef* Def = Find(ItemId);
	return Def && Def->bSeed;
}

FString FarmItems::GetDescription(FName ItemId)
{
	const FFarmItemDef* Def = Find(ItemId);
	return Def ? FString(Def->Description) : FString();
}
