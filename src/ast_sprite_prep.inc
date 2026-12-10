/* AST46: allowlisted, differentially tested prep handlers. Active AI is separate. */
bool Sprite_AstPrepSupported(unsigned type) {
  switch (type) {
    case 0x01:
    case 0x0B:
    case 0x0D:
    case 0x13:
    case 0x17:
    case 0x1D:
    case 0x20:
    case 0x27:
    case 0x2A:
    case 0x2F:
    case 0x30:
    case 0x33:
    case 0x37:
    case 0x3C:
    case 0x3E:
    case 0x4C:
    case 0x4D:
    case 0x4E:
    case 0x4F:
    case 0x51:
    case 0x52:
    case 0x55:
    case 0x58:
    case 0x5B:
    case 0x61:
    case 0x62:
    case 0x66:
    case 0x67:
    case 0x79:
    case 0x7E:
    case 0x80:
    case 0x81:
    case 0x83:
    case 0x84:
    case 0x86:
    case 0x8E:
    case 0x99:
    case 0x9B:
    case 0xA5:
    case 0xAC:
    case 0xB2:
    case 0xB3:
    case 0xBA:
    case 0xBC:
    case 0xC4:
    case 0xC5:
    case 0xC6:
    case 0xD1:
    case 0xD2:
    case 0xD4:
    case 0xD8:
    case 0xDA:
    case 0xDC:
    case 0xE0:
    case 0xE4:
      return true;
    case 0x09: case 0x53:
    case 0x08: case 0x0A:
    case 0xD3: case 0xE9: case 0xEA: case 0xEB: case 0xA1: case 0xB5: case 0xBB: case 0xE3: case 0x11: case 0x1E: case 0x36: case 0x73: case 0xA7: case 0xCE: return ZeldaAstOriginalCampaign();
    default: return false;
  }
}
bool Sprite_TryInitializeAst(int k) {
  if (!Sprite_IsAstConfigured() || k < 0 || k >= 16 || sprite_state[k] != 8 || !Sprite_AstPrepSupported(sprite_type[k])) return false;
  SpritePrep_LoadProperties(k);
  sprite_state[k]++;
  switch (sprite_type[k]) {
    case 0x11: case 0x36: Sprite_AstPrepareCustomActor(k); break;
    case 0x01: SpritePrep_Vulture(k); break;
    case 0x08: case 0x0A: Sprite_AstPrepareOctorok(k); break;
    case 0x09: SpritePrep_Moldorm(k); break;
    case 0x53: SpritePrep_ArmosKnight(k); break;
    case 0x0B: SpritePrep_DoNothingA(k); break;
    case 0x0D: SpritePrep_DoNothingA(k); break;
    case 0x13: SpritePrep_MiniHelmasaur(k); break;
    case 0x17: SpritePrep_DoNothingA(k); break;
    case 0x1D: SpritePrep_IgnoreProjectiles(k); break;
    case 0x1E: SpritePrep_CrystalSwitch(k); break;
    case 0x20: SpritePrep_DoNothingA(k); break;
    case 0x27: SpritePrep_DoNothingA(k); break;
    case 0x2A: SpritePrep_IgnoreProjectiles(k); break;
    case 0x2F: SpritePrep_IgnoreProjectiles(k); break;
    case 0x30: SpritePrep_IgnoreProjectiles(k); break;
    case 0x33: SpritePrep_RupeePull(k); break;
    case 0x37: SpritePrep_IgnoreProjectiles(k); break;
    case 0x3C: SpritePrep_IgnoreProjectiles(k); break;
    case 0x3E: SpritePrep_DoNothingA(k); break;
    case 0x4C: SpritePrep_Geldman(k); break;
    case 0x4D: SpritePrep_Kyameron(k); break;
    case 0x4E: SpritePrep_Popo(k); break;
    case 0x4F: SpritePrep_Popo2(k); break;
    case 0x51: SpritePrep_DoNothingD(k); break;
    case 0x52: SpritePrep_KingZora(k); break;
    case 0x55: SpritePrep_SwimmingZora(k); break;
    case 0x58: SpritePrep_DoNothingA(k); break;
    case 0x5B: SpritePrep_Spark(k); break;
    case 0x61: SpritePrep_DoNothingA(k); break;
    case 0x62: SpritePrep_MasterSword(k); break;
    case 0x66: SpritePrep_WallCannon(k); break;
    case 0x67: SpritePrep_WallCannon(k); break;
    case 0x79: SpritePrep_OverworldBonkItem(k); break;
    case 0x7E: SpritePrep_FireBar(k); break;
    case 0x80: SpritePrep_DoNothingG(k); break;
    case 0x81: SpritePrep_DoNothingG(k); break;
    case 0x83: SpritePrep_Eyegore(k); break;
    case 0x84: SpritePrep_Eyegore(k); break;
    case 0x86: SpritePrep_Kodongo(k); break;
    case 0x8E: SpritePrep_DoNothingG(k); break;
    case 0x99: SpritePrep_DoNothingA(k); break;
    case 0x9B: SpritePrep_DoNothingA(k); break;
    case 0xA1: Sprite_AstPrepareAttendant(k); break;
    case 0xA5: SpritePrep_Zazakku(k); break;
    case 0xA7:
      // Original AST $86:8FAA retains the subtype bit but uses palette
      // 0x0d for the Week 1 room $24 encounter (original executable rule).
      sprite_subtype[k] = sprite_x_lo[k] & 16;
      if (sprite_subtype[k])
        sprite_oam_flags[k] = !g_ram[0x2b2] && BYTE(dungeon_room_index) == 0x24 ? 13 : 7;
      break;
    case 0xAC: SpritePrep_OverworldBonkItem(k); break;
    case 0xB2: SpritePrep_NiceBee(k); break;
    case 0xB3: SpritePrep_PedestalPlaque(k); break;
    case 0xBA: SpritePrep_Whirlpool(k); break;
    case 0xB5: Sprite_AstPrepareRentalOffer(k); break;
    case 0xBB: Sprite_AstPrepareShopkeeper(k); break;
    case 0xBC: SpritePrep_IgnoreProjectiles(k); break;
    case 0xC4: SpritePrep_DoNothingA(k); break;
    case 0xC5: SpritePrep_IgnoreProjectiles(k); break;
    case 0xC6: SpritePrep_IgnoreProjectiles(k); break;
    case 0x73:
      sprite_ignore_projectile[k]++;
      sprite_oam_flags[k] = 6;
      if (g_ram[0x2b2] == 6) {
        sprite_ai_state[k] = 9; sprite_oam_flags[k] = 7; sprite_D[k] = 9;
        Sprite_SetX(k, Sprite_GetX(k) + 8);
      } else if (player_is_indoors) {
        if (g_ram[0xf2ee] & 0x80) {
          sprite_ai_state[k] = 3; sprite_D[k] = 1; sprite_x_lo[k] += 3;
        }
      } else if ((g_ram[0xf2ee] & 0x80) || g_ram[0xf3ce] == 9) {
        sprite_state[k] = 0;
      } else {
        sprite_flags3[k] = 0x4d; sprite_oam_flags[k] = 7;
        sprite_ai_state[k] = g_ram[0x1ffff] >= 0x18 ? 6 : 4;
        sprite_defl_bits[k] = 0x80;
      }
      break;
    case 0xCE:
      // Original AST repurposes the ALTTP Blind slot. Its initializer
      // positions the episode actor and selects the event-dependent state.
      sprite_ignore_projectile[k]++;
      sprite_A[k] = sprite_D[k] = 0;
      Sprite_SetX(k, Sprite_GetX(k) + (g_ram[0x2b2] == 6 ? 8 : -4));
      if (g_ram[0x1e06]) {
        sprite_D[k]++;
        sprite_ai_state[k] = 2;
      }
      break;
    case 0xD1: SpritePrep_DoNothingA(k); break;
    case 0xD2: SpritePrep_IgnoreProjectiles(k); break;
    case 0xD3: Sprite_AstPrepareDungeonHelper(k); break;
    case 0xD4: SpritePrep_IgnoreProjectiles(k); break;
    case 0xD8: SpritePrep_Absorbable(k); break;
    case 0xDA: SpritePrep_Absorbable(k); break;
    case 0xDC: SpritePrep_Absorbable(k); break;
    case 0xE0: SpritePrep_Absorbable(k); break;
    case 0xE3: {
      bool carry = false;
      sprite_A[k] = Sprite_AstRandom(&carry) & 1;
      sprite_D[k] = sprite_A[k] ^ 1;
      SpritePrep_Absorbable(k);
      break;
    }
    case 0xE4: SpritePrep_SmallKey(k); break;
    case 0xE9: Sprite_AstPreparePotionShop(k); break;
    case 0xEA: case 0xEB: SpritePrep_HeartContainer(k); break;
    default: abort();
  }
  return true;
}

// Original opening elder prep has an active-handler fall-through. This
// helper stops immediately before that fall-through; the original-only
// SpriteModule_Initialize calls the bounded active handler immediately after it.
void ZeldaAstPrepareOpeningElderPrefix(int k) {
  assert(ZeldaAstOriginalCampaign() && (unsigned)k < 16 && sprite_type[k] == 0x16 && sprite_state[k] == 8);
  SpritePrep_LoadProperties(k);
  sprite_state[k]++;
  sprite_ignore_projectile[k]++;
  cur_object_index = k;
  sprite_C[k] = 0;
  bool alternate_avatar = (g_ram[0xf3c8] & 1) != 0;
  switch (BYTE(dungeon_room_index)) {
  case 0x61:
    if (alternate_avatar) sprite_subtype2[k] = 3;
    if (g_ram[0x2b2]) Sprite_SetX(k, Sprite_GetX(k) - 8);
    break;
  case 0x4e: case 0x60: case 0x0e:
    sprite_subtype2[k] = BYTE(dungeon_room_index) == 0x4e ? (alternate_avatar ? 8 : 4) :
                         BYTE(dungeon_room_index) == 0x60 ? (alternate_avatar ? 13 : 9) :
                         (alternate_avatar ? 19 : 14);
    Sprite_SetX(k, Sprite_GetX(k) + 8);
    break;
  default: abort();
  }
}
