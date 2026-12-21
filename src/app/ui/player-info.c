// SPDX-FileCopyrightText: © 2026 Phil Armstead <philarmstead@mailbox.org>
// SPDX-License-Identifier: GPL-3.0-or-later

#include "app/entities.h"
#include "app/maths.h"
#include "app/player.h"
#include "app/ui.h"
#include "app/helpers/formatter.h"
#include "app/helpers/icons.h"
#include "app/helpers/ratings.h"
#include "app/helpers/vector.h"
#include "core/logger.h"

#include <stdlib.h>
#include <string.h>


static const char *positionGroupedNames[POSITION_GROUPED_COUNT] = {
	"Goalkeeper",
	"Full back",
	"Centre back",
	"Wing back",
	"Defensive midfielder",
	"Midfielder",
	"Winger",
	"Attacking midfielder",
	"Striker"
};

static void onPlayerInfoClicked(
	GtkGestureClick *gesture,
	int clickCount,
	double x,
	double y,
	gpointer userData
) {
	GtkWidget *window = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
	GtkWidget *commonNameLabel = GTK_WIDGET(userData);

	if (gtk_widget_pick(window, x, y, GTK_PICK_DEFAULT) != commonNameLabel) {
		gtk_label_set_selectable(GTK_LABEL(commonNameLabel), false);
		gtk_label_set_selectable(GTK_LABEL(commonNameLabel), true);
	}

	(void)clickCount;
}

static void setPercentage(GtkBuilder *builder, const char *id, const int16_t basisPoints, const bool inverted) {
	char buffer[FORMATTER_PERCENTAGE_SIZE];
	formatter_formatPercentage(fabsf((float)basisPoints / 100.f), inverted, buffer);
	gtk_label_set_markup(GTK_LABEL(gtk_builder_get_object(builder, id)), buffer);
}

static void clearBox(GtkBox *box) {
	GtkWidget *child;
	while ((child = gtk_widget_get_first_child(GTK_WIDGET(box))) != NULL) {
		gtk_box_remove(box, child);
	}
}

static GtkBox *appendRole(GtkBox *boxRoles, const char *name, const char *value) {
	GtkWidget *parent = gtk_box_new(GTK_ORIENTATION_VERTICAL, 2);
	gtk_box_append(boxRoles, parent);

	GtkWidget *labelContainer = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 0);
	GtkWidget *roleLabel = gtk_label_new(name);
	gtk_label_set_xalign(GTK_LABEL(roleLabel), 0);
	gtk_widget_add_css_class(roleLabel, "heading");
	gtk_widget_set_hexpand(roleLabel, true);
	gtk_box_append(GTK_BOX(labelContainer), roleLabel);

	GtkWidget *roleValue = gtk_label_new(value);
	gtk_widget_add_css_class(roleValue, "heading");
	gtk_widget_add_css_class(roleValue, "accent-orange");
	gtk_widget_add_css_class(roleValue, "role-value");
	gtk_box_append(GTK_BOX(labelContainer), roleValue);

	gtk_box_append(GTK_BOX(parent), labelContainer);
	return GTK_BOX(parent);
}

/**
 * The window outlives whatever it was opened from — a row pointing into gameContext.players, or a
 * stack temporary from the "show current player" lookup — so it keeps its own copy, which the cache
 * re-matches to the live player by uid on every publish.
 */
void ui_createPlayerInfoWindow(const Player *player) {
	if (player == NULL) {
		return;
	}

	PlayerSnapshot *snapshot = playerSnapshot_createOne(player);
	if (snapshot == NULL) {
		return;
	}

	const WindowContext context = openWindow("player-info", "window:player-info", WINDOW_PLAYER_INFO, snapshot);
	g_object_set_data_full(G_OBJECT(context.window), "player-info:player", snapshot, playerSnapshot_free);

	ui_renderPlayerInfoWindow(context);
	GtkWidget *commonNameLabel = GTK_WIDGET(gtk_builder_get_object(context.builder, "label:common-name"));
	GtkGestureClick *clickGesture = GTK_GESTURE_CLICK(gtk_gesture_click_new());
	gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(clickGesture), GTK_PHASE_CAPTURE);
	g_signal_connect(clickGesture, "pressed", G_CALLBACK(onPlayerInfoClicked), commonNameLabel);
	gtk_widget_add_controller(context.window, GTK_EVENT_CONTROLLER(clickGesture));
	ui_presentWindow(context);

	// This has to come after the window has been presented
	// so the label doesn't come auto-highlighted
	gtk_label_set_selectable(GTK_LABEL(commonNameLabel), true);
}

void ui_rebindPlayerInfoWindow(const WindowContext context, const PlayerLookup *lookup) {
	playerSnapshot_refresh(context.data, lookup);
	ui_renderPlayerInfoWindow(context);
}

void ui_renderPlayerInfoWindow(WindowContext context) {
	const PlayerSnapshot *snapshot = context.data;
	if (snapshot == NULL || snapshot->count == 0) {
		return;
	}

	getSortedPositionRatings(&snapshot->players[0]);
	const Player *player = &snapshot->players[0];

	// Player name
	GtkLabel *commonNameLabel = GTK_LABEL(GTK_WIDGET(gtk_builder_get_object(context.builder, "label:common-name")));
	if (player->commonName[0] == '\0') {
		char buffer[PERSON_FORENAME_LENGTH + PERSON_SURNAME_LENGTH + 2];
		snprintf(buffer, sizeof(buffer), "%s %s", player->forename, player->surname);
		gtk_label_set_text(commonNameLabel, buffer);
	} else {
		gtk_label_set_text(commonNameLabel, player->commonName);
	}

	// Player vitals
	{
		char buffer[8];
		snprintf(buffer, 8, "%d yrs", player->age);
		GtkLabel *ageLabel = GTK_LABEL(GTK_WIDGET(gtk_builder_get_object(context.builder, "label:age")));
		gtk_label_set_text(ageLabel, buffer);

		snprintf(buffer, 8, "%d kg", player->weight);
		GtkLabel *weightLabel = GTK_LABEL(GTK_WIDGET(gtk_builder_get_object(context.builder, "label:weight")));
		gtk_label_set_text(weightLabel, buffer);
		snprintf(buffer, 8, "%d cm", player->height);
		GtkLabel *heightLabel = GTK_LABEL(GTK_WIDGET(gtk_builder_get_object(context.builder, "label:height")));
		gtk_label_set_text(heightLabel, buffer);
	}

	// Player status
	GtkWidget *isFastLearner = GTK_WIDGET(gtk_builder_get_object(context.builder, "widget:is-fast-learner"));
	gtk_widget_set_visible(isFastLearner, player->canDevelopQuickly);
	GtkWidget *isHotProspect = GTK_WIDGET(gtk_builder_get_object(context.builder, "widget:is-hot-prospect"));
	gtk_widget_set_visible(isHotProspect, player->isHotProspect);


	// Player nationalities
	GtkBox *nationalityBox = GTK_BOX(GTK_WIDGET(gtk_builder_get_object(context.builder, "label:nationality")));
	clearBox(nationalityBox);
	uint8_t nationalityIndex = 0;
	while (nationalityIndex < 4 && player->nationality[nationalityIndex] != 0xFF) {
		const Nation *nation = entities_getNation(player->nationality[nationalityIndex]);
		if (nation == NULL) {
			nationalityIndex++;
			continue;
		}

		char pathToFlag[256] = {0};
		snprintf(
			pathToFlag,
			sizeof(pathToFlag),
			RESOURCE_BASE "/assets/flags/%s.png",
			nation->code
		);
		GtkWidget *flagImage = gtk_image_new_from_resource(pathToFlag);
		gtk_box_append(nationalityBox, flagImage);
		gtk_widget_set_tooltip_text(flagImage, nation->name);
		nationalityIndex++;
	}

	// Club name
	GtkLabel *clubNameLabel = GTK_LABEL(GTK_WIDGET(gtk_builder_get_object(context.builder, "label:club-name")));
	const Club *club = entities_getClub(player->clubIndex);
	if (player->clubIndex == -1) {
		gtk_label_set_text(clubNameLabel, "Free agent");
	} else {
		gtk_label_set_text(clubNameLabel, club != NULL ? club->name : "");
	}

	const PositionWeights *positionWeights = getWeightsForPosition(player->ratings[0].position);
	float max = 0;
	for (uint64_t i = 0; i < vector_length(positionWeights->weights); ++i) {
		if (positionWeights->weights[i].weight > max) {
			max = positionWeights->weights[i].weight;
		}
	}

	char buffer[8] = {0};
	char widgetId[64];
	GtkLabel *label;
	GtkWidget *widget;
#define SET_ROW_TEXT_AND_HIGHLIGHT(id, attributeIndex) {																									\
		snprintf(buffer, 8, "%d", convertTo20Scale(player->attributes[attributeIndex]));											\
		snprintf(widgetId, 64, "label:%s", id);																																\
		label = GTK_LABEL(GTK_WIDGET(gtk_builder_get_object(context.builder, widgetId)));											\
		gtk_label_set_text(label, buffer);																																		\
		snprintf(widgetId, 64, "row:%s", id);																																	\
		widget = GTK_WIDGET(gtk_builder_get_object(context.builder, widgetId));																\
		gtk_widget_remove_css_class(widget, "attribute-row--high");																						\
		gtk_widget_remove_css_class(widget, "attribute-row--mid");																						\
		for (size_t weightIndex = 0; weightIndex < vector_length(positionWeights->weights); ++weightIndex) {	\
			if (positionWeights->weights[weightIndex].attribute == attributeIndex) {												\
				if (positionWeights->weights[weightIndex].weight > max * 0.5f) {																\
					gtk_widget_add_css_class(widget, "attribute-row--high");																				\
				} else if (positionWeights->weights[weightIndex].weight > max * 0.15f) {												\
					gtk_widget_add_css_class(widget, "attribute-row--mid");																					\
				}																																																	\
				break;																																														\
			}																																																		\
		}																																																			\
	}

	// Ability scores
	{
		GtkLabel *caLabel = GTK_LABEL(GTK_WIDGET(gtk_builder_get_object(context.builder, "label:ca")));
		GtkLabel *paLabel = GTK_LABEL(GTK_WIDGET(gtk_builder_get_object(context.builder, "label:pa")));
		char ability[4] = {0};
		snprintf(ability, 4, "%d", player->ca);
		gtk_label_set_label(caLabel, ability);
		snprintf(ability, 4, "%d", player->pa);
		gtk_label_set_label(paLabel, ability);
	}

	// Footedness
	GtkBox *footednessBox = GTK_BOX(GTK_WIDGET(gtk_builder_get_object(context.builder, "box:footedness")));
	clearBox(footednessBox);
	char iconBuffer[16] = {0};
	GtkWidget *leftShoe = icons_new(ICON_SHOE_LEFT, icons_footQuantise(player->attributes[ATTR_LEF]));
	snprintf(iconBuffer, 16, "Left foot: %d", player->attributes[ATTR_LEF] / 5);
	gtk_widget_set_tooltip_text(leftShoe, iconBuffer);
	gtk_box_append(footednessBox, leftShoe);
	GtkWidget *rightShoe = icons_new(ICON_SHOE_RIGHT, icons_footQuantise(player->attributes[ATTR_RIG]));
	snprintf(iconBuffer, 16, "Right foot: %d", player->attributes[ATTR_RIG] / 5);
	gtk_widget_set_tooltip_text(rightShoe, iconBuffer);
	gtk_box_append(footednessBox, rightShoe);

	GtkBox *moraleBox = GTK_BOX(GTK_WIDGET(gtk_builder_get_object(context.builder, "box:morale")));
	clearBox(moraleBox);
	GtkWidget *face = icons_new(ICON_FACE, icons_moraleQuantise(player->morale));
	snprintf(iconBuffer, 16, "Morale: %d", player->morale);
	gtk_widget_set_tooltip_text(face, iconBuffer);
	gtk_box_append(moraleBox, face);

	setPercentage(context.builder, "label:condition", (int16_t)player->condition, false);
	setPercentage(context.builder, "label:sharpness", (int16_t)player->sharpness, false);
	setPercentage(context.builder, "label:fatigue", player->fatigue, true);

	// Attributes
	GtkWidget *boxGoalkeeper = GTK_WIDGET(gtk_builder_get_object(context.builder, "box:attribute:goalkeeper"));
	GtkWidget *boxTechnical = GTK_WIDGET(gtk_builder_get_object(context.builder, "box:attribute:technical"));

	if (player->positions[0] < 12) {
		gtk_widget_set_visible(boxTechnical, true);
		gtk_widget_set_visible(boxGoalkeeper, false);

		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:corners", ATTR_COR);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:crossing", ATTR_CRO);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:dribbling", ATTR_DRI);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:finishing", ATTR_FIN);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:first-touch", ATTR_FIR);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:free-kicks", ATTR_FRE);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:heading", ATTR_HEA);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:long-shots", ATTR_LON);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:long-throws", ATTR_LTH);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:marking", ATTR_MAR);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:passing", ATTR_PAS);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:penalty-taking", ATTR_PEN);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:tackling", ATTR_TCK);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:technical:technique", ATTR_TEC);
	} else {
		gtk_widget_set_visible(boxGoalkeeper, true);
		gtk_widget_set_visible(boxTechnical, false);

		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:aerial-reach", ATTR_AER);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:command-of-area", ATTR_CMD);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:communication", ATTR_COM);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:eccentricity", ATTR_ECC);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:first-touch", ATTR_FIR);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:handling", ATTR_HAN);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:kicking", ATTR_KIC);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:one-on-ones", ATTR_ONE);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:passing", ATTR_PAS);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:punching-tendency", ATTR_TTP);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:reflexes", ATTR_REF);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:rushing-out-tendency", ATTR_TRO);
		SET_ROW_TEXT_AND_HIGHLIGHT("attribute:goalkeeper:throwing", ATTR_THR);
	}

	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:aggression", ATTR_AGG);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:anticipation", ATTR_ANT);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:bravery", ATTR_BRA);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:concentration", ATTR_CNT);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:composure", ATTR_CMP);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:decisions", ATTR_DEC);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:determination", ATTR_DET);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:flair", ATTR_FLA);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:leadership", ATTR_LDR);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:off-the-ball", ATTR_OTB);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:positioning", ATTR_POS);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:teamwork", ATTR_TEA);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:vision", ATTR_VIS);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:mental:work-rate", ATTR_WOR);

	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:physical:acceleration", ATTR_ACC);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:physical:agility", ATTR_AGI);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:physical:balance", ATTR_BAL);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:physical:jumping-reach", ATTR_JUM);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:physical:natural-fitness", ATTR_NAT);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:physical:pace", ATTR_PAC);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:physical:stamina", ATTR_STA);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:physical:strength", ATTR_STR);

	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:adaptability", ATTR_ADA);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:ambition", ATTR_AMB);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:consistency", ATTR_CON);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:controversy", ATTR_CNY);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:dirtiness", ATTR_DIR);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:important-matches", ATTR_IMP);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:injury-proneness", ATTR_INJ);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:loyalty", ATTR_LOY);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:pressure", ATTR_PRE);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:professionalism", ATTR_PRO);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:sportsmanship", ATTR_SPO);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:temperament", ATTR_TEM);
	SET_ROW_TEXT_AND_HIGHLIGHT("attribute:hidden:versatility", ATTR_VER);

	// Ratings
	{
		GtkBox *boxRoles = GTK_BOX(GTK_WIDGET(gtk_builder_get_object(context.builder, "box:top-roles")));
		clearBox(boxRoles);
		uint8_t i = 0;
		while (i < POSITION_GROUPED_COUNT && player->ratings[i].value > 0.f) {
			char valueBuffer[8] = {0};
			snprintf(valueBuffer, 8, "%.1f", player->ratings[i].value);
			GtkBox *parent = appendRole(boxRoles, positionGroupedNames[player->ratings[i].position], valueBuffer);

			GtkWidget *progressBar = gtk_progress_bar_new();
			gtk_progress_bar_set_fraction(GTK_PROGRESS_BAR(progressBar), player->ratings[i].value / 100.0f);
			gtk_widget_add_css_class(progressBar, "role-bar");

			gtk_box_append(parent, progressBar);

			i++;
		}

		const struct {
			const char *name;
			float score;
		} scores[] = {
			{ "Advanced Forward", getAdvancedForwardScore(player) },
			{ "Defensive Midfielder (support)", getDefensiveMidfielderScore(player) },
			{ "Sweeper Keeper (defend)", getSweeperKeeperScore(player) },
			{ "Ball Playing Defender (defend)", getBallPlayingDefenderScore(player) },
			{ "Full-Back (attack)", getFullBackScore(player) },
		};
		for (size_t s = 0; s < sizeof(scores) / sizeof(*scores); ++s) {
			if (isfinite(scores[s].score)) {
				char scoreBuffer[16];
				snprintf(scoreBuffer, sizeof(scoreBuffer), "%+.2f", scores[s].score);
				gtk_widget_set_tooltip_text(
					GTK_WIDGET(appendRole(boxRoles, scores[s].name, scoreBuffer)),
					"Expected change in the team's goal difference per match, against a player with 10 in every attribute"
				);
			}
		}
	}
}
