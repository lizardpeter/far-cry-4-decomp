// The players of the server as the game's friends (friends.cpp), and what they invite to (invitations.cpp).
#pragma once

// The name of a friend, by the id that the game knows them by.
const char* FriendName(const char* id);
// The id of the friend of that name, or null.
const char* FriendNamed(const char* name);
// Whether they are in a match or campaign now, as far as the game has been told.
bool IsFriendPlaying(const char* id);

// Somebody has invited the player. The game now asks the server about their session, and then has the invitation.
void InvitedBy(const char* id);
// Invites them to where the player is, as the page of friends does. False without such a friend.
bool InviteFriend(const char* name);
// Asks the player, if there is something to ask and they are in the menus. For every frame.
void AskAboutInvitation();
