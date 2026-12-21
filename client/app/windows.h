#ifndef NANOMMO_CLIENT_APP_WINDOWS_H_
#define NANOMMO_CLIENT_APP_WINDOWS_H_

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "client/figures/item_previews.h"
#include "client/net/link.h"
#include "client/net/predicted_bag.h"
#include "client/render/renderer.h"
#include "client/ui/bag_window.h"
#include "client/ui/character_screen.h"
#include "client/ui/chat_window.h"
#include "client/ui/craft_window.h"
#include "client/ui/design_window.h"
#include "client/ui/duel_window.h"
#include "client/ui/guild_window.h"
#include "client/ui/help_window.h"
#include "client/ui/herald_window.h"
#include "client/ui/layout.h"
#include "client/ui/map.h"
#include "client/ui/menu.h"
#include "client/ui/merchant_window.h"
#include "client/ui/party_window.h"
#include "client/ui/quest_window.h"
#include "client/ui/settings.h"
#include "client/ui/skills_window.h"
#include "client/ui/talk_window.h"
#include "client/ui/trade_window.h"
#include "client/ui/trainer_window.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The windows over the world, with the keys that open them, the order Escape
/// closes them in, and what the player asks the server for in them. The
/// content they're made with lives as long as they do.
struct Windows {
  explicit Windows(const Content& content);

  Windows(const Windows&) = delete;
  Windows& operator=(const Windows&) = delete;

  /// Closes the window on top, the menu's settings first and the character
  /// screen last. False when none was open.
  bool CloseTop();

  /// The keys that open and close the windows while the player isn't typing,
  /// such as I for the bag and M for the map.
  void Keys();

  /// Opens the window of the NPC the player clicked on.
  void Open(const Figure& npc);

  /// Draws the character and the items into their textures, before the frame.
  void Render(const Renderer& renderer);

  /// Builds the windows in the frame's GUI and sends what the player asks for
  /// in them with what we sent last, so that we keep moving as we were. The
  /// item on the ground the player clicked is picked up, unless a window did
  /// something with an item in this frame.
  Menu::Choice Build(Link& connection, const protocol::Input& sent,
                     const std::vector<Figure>& figures, const Content& content,
                     const Layout& layout, uint32_t pick_up, Settings& settings,
                     bool* reset_hotbar);

  Menu menu;
  HelpWindow help;
  CharacterScreen character;
  BagWindow bag;
  ItemPreviews item_previews;
  GuildWindow guild;
  TradeWindow trade;
  DuelWindow duel;
  PartyWindow party;
  ChatWindow chat;
  TalkWindow talk;
  TrainerWindow trainer;
  MerchantWindow merchant;
  DesignWindow design;
  HeraldWindow herald;
  QuestWindow quest;
  QuestLog quest_log;
  CraftWindow craft;
  SkillsWindow skills;
  PredictedBag predicted_bag;
  LandMap land_map;
  bool map_open = false;
  // Whether we were trading last frame, so that the bag opens as a trade
  // does.
  bool trading = false;
  // Whether the chat has the size the settings kept.
  bool chat_restored = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_WINDOWS_H_
