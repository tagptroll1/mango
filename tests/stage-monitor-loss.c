/* A dock outlives its monitor disappearing (hibernate drops outputs) and is
 * back on it, docked, when the output returns. */
#include "stage-fixture.h"

static struct wlr_output output2 = {.name = "DP-2"};
static const Layout *layout_of_other;

static Client *docked_client(int32_t edge, int32_t tier) {
	setup(true, 0, 0, false);
	other.wlr_output = &output2;
	other_pertag.ltidxs[0] = layout_of_other;
	Client *c = add_card(0, (struct wlr_box){20, 500, 324, 244});
	stage_dock_client(c, edge, tier);
	return c;
}

/* What monitor_close does to the clients, then what arrange does on the
 * monitor they landed on. */
static void lose(Client *c, Monitor *m, Monitor *to) {
	stage_monitor_close(m);
	client_change_mon(c, to);
	if (to) {
		if (is_stage_layout(to))
			stage(to);
		else
			stage_release_all(to);
	}
}

static bool json_docked(Client *c) {
	cJSON *obj = cJSON_CreateObject();
	stage_client_json(c, obj);
	bool docked = cJSON_IsObject(cJSON_GetObjectItem(obj, "stage_dock"));
	cJSON_Delete(obj);
	return docked;
}

static void check_dock(Client *c, const char *name, Monitor *on, int32_t edge,
					   int32_t tier) {
	char detail[160];
	snprintf(detail, sizeof(detail), "docked %d min %d edge %d tier %d",
			 c->stage.docked, c->isminimized, c->stage.dock_edge,
			 c->stage.dock_tier);
	check(c->stage.docked && c->isminimized && c->mon == on &&
			  c->stage.dock_edge == edge && c->stage.dock_tier == tier &&
			  json_docked(c),
		  name, detail);
}

static void check_undock(Client *c, const char *name) {
	bool changed = stage_undock_window(c) == STAGE_CHANGED;
	char detail[96];
	snprintf(detail, sizeof(detail), "box %d,%d %dx%d", c->geom.x, c->geom.y,
			 c->geom.width, c->geom.height);
	check(changed && !c->stage.docked && c->stage.staged &&
			  abs(c->geom.x - config.stage.shrink_zone) <= 1,
		  name, detail);
}

int main(void) {
	const Layout *others[] = {&tile_layout, &stage_layout};
	const char *kinds[] = {"tiling", "stage"};

	for (int32_t k = 0; k < 2; k++) {
		char name[96];
		layout_of_other = others[k];

		/* Monitor 1 removed with monitor 2 present. */
		Client *c = docked_client(STAGE_DOCK_LEFT, STAGE_DOCK_MINI);
		lose(c, &mon, &other);
		snprintf(name, sizeof(name), "removed, parked on %s monitor", kinds[k]);
		check_dock(c, name, &other, STAGE_DOCK_LEFT, STAGE_DOCK_MINI);
		check(!strcmp(c->oldmonname, "DP-1"), "removed, home kept",
			  c->oldmonname);

		/* Another output coming back is not its home. */
		check(!stage_dock_return(c, &other) && c->stage.docked,
			  "other output is not home", NULL);

		c->stage.dock_y = 5000;
		Monitor back = mon;
		check(stage_dock_return(c, &back), "returned, taken back", NULL);
		check(c->stage.dock_y == back.m.height, "returned, dock_y clamped",
			  NULL);
		check_dock(c, "returned, still docked", &back, STAGE_DOCK_LEFT,
				  STAGE_DOCK_MINI);
		check_undock(c, "returned, undock restores");

		/* Every output gone, monitor 1 first back. */
		c = docked_client(STAGE_DOCK_RIGHT, STAGE_DOCK_FULL);
		lose(c, &mon, &other);
		lose(c, &other, NULL);
		snprintf(name, sizeof(name), "all gone (%s), still docked", kinds[k]);
		check(c->stage.docked && c->isminimized && !c->mon &&
				  !strcmp(c->oldmonname, "DP-1"),
			  name, c->oldmonname);
		check(!stage_dock_return(c, &other), "all gone, other not home", NULL);
		check(stage_dock_return(c, &mon), "all gone, home returned", NULL);
		check_dock(c, "all gone, back on home", &mon, STAGE_DOCK_RIGHT,
				   STAGE_DOCK_FULL);
	}

	return failures ? EXIT_FAILURE : EXIT_SUCCESS;
}
