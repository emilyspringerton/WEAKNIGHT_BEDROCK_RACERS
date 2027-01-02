/* rules.h -- this game's decisions, as PARENA compiled them. Written by scripts/gen_rules.sh: do not edit. */
#ifndef RACERS_RULES_H
#define RACERS_RULES_H

/* rally_rules.prn */
int rally_mass_kg(void);
int rally_wheel_radius_mm(void);
int rally_final_drive_milli(void);
int rally_drivetrain_eff_permille(void);
int rally_inertia_permille(int overall_milli);
int rally_cda_milli(void);
int rally_brake_g_permille(void);
int rally_engine_brake_nm(void);
int rally_gear_count(void);
int rally_gear_ratio_milli(int gear);
int rally_idle_rpm(void);
int rally_redline_rpm(void);
int rally_limiter_rpm(void);
int rally_launch_rpm(void);
int rally_lerp(int a, int b, int x, int lo, int hi);
int rally_torque_nm(int rpm);
int rally_upshift_rpm(int throttle_pm);
int rally_downshift_rpm(int throttle_pm);
int rally_auto_gear(int gear, int rpm, int rpm_below, int throttle_pm);
int rally_shift_ticks(void);
int rally_surface_tarmac(void);
int rally_surface_dirt(void);
int rally_surface_gravel(void);
int rally_surface_grass(void);
int rally_surface_sand(void);
int rally_surface_grip_permille(int surface);
int rally_surface_roll_permille(int surface);
int rally_steer_on_milli(void);
int rally_steer_off_milli(void);
int rally_power_side_cost_permille(void);
int rally_yaw_headroom_permille(int kmh);
int rally_low_speed_grip_permille(int kmh, int surface);
int rally_steer_lock_mdeg(int kmh);
int rally_handbrake_rear_grip_permille(void);
int rally_slide_recovery_permille(void);
int rally_engine_drag_nm(int rpm);
int rally_engine_inertia_gm2(void);
int rally_idle_assist_nm(int rpm);
int rally_stall_rpm(void);
int rally_crank_pedal_permille(void);
int rally_crank_ticks(void);
int rally_bump_start_rpm(void);
int rally_clutch_capacity_nm(void);
int rally_clutch_engage_permille(int pedal_pm);
int rally_clutch_press_milli(void);
int rally_clutch_release_milli(void);
int rally_clutch_shift_pedal_permille(void);
int rally_overrev_rpm(void);
int rally_susp_step_milli(void);
int rally_susp_travel_milli(void);
int rally_susp_gravity_milli(void);
int rally_susp_droop_milli(void);
int rally_susp_spring_milli(void);
int rally_susp_damp_milli(void);
int rally_susp_bump_milli(void);
int rally_street_grip_permille(int kmh, int surface);
int rally_street_headroom_permille(int kmh);
int rally_street_power_cost_permille(void);

/* race_rules.prn */
int race_mode_count(void);
int race_max_racers(void);
int race_min_racers(int mode);
int race_lobby_ms(int mode);
int race_lobby_go(int mode, int racers, int open_ms);
int race_grid_ms(void);
int race_countdown_ms(void);
int race_countdown_light(int ms_left);
int race_laps(int mode, int track_laps, int racers);
int race_session_ms(int mode);
int race_dnf_grace_ms(void);
int race_should_end(int mode, int race_ms, int running, int finished, int since_first_finish_ms);
int race_results_ms(void);
int race_points(int pos);
int race_elim_cut(int mode, int lap, int running);
int race_cars_collide(int mode);
int race_recover_ms(void);
int race_stuck_ms(void);
int race_next_track(int track, int count);
int race_car_manual_default(void);
int race_cab_near(int dx_cm, int dy_cm, int dz_cm);
int race_menu_bots_default(void);
int race_menu_bots_max(void);
int race_menu_port(void);
int race_cam_dist_cu(int kmh);
int race_cam_height_cu(int kmh);
int race_cam_aim_ahead_cu(void);
int race_cam_aim_height_cu(void);
int race_cam_follow_milli(void);

/* race_tracks.prn */
int race_track_count(void);
int race_track_scene(int track);
int race_track_point_count(int track);
int race_track_half_width(int track);
int race_track_laps(int track);
int race_track_0_x(int i);
int race_track_1_x(int i);
int race_track_2_x(int i);
int race_track_x(int track, int i);
int race_track_0_z(int i);
int race_track_1_z(int i);
int race_track_2_z(int i);
int race_track_z(int track, int i);
int race_track_surface(int track, int dist);
int race_track_offtrack_dist(int track);

/* racebot_rules.prn */
int racebot_lookahead(int kmh);
int racebot_brake_window(int kmh);
int racebot_corner_kmh(int turn_deg, int grip_pm, int skill_pm);
int racebot_throttle_pm(int kmh, int target_kmh);
int racebot_brake_pm(int kmh, int target_kmh);
int racebot_steer_pm(int err_ddeg);
int racebot_handbrake(int err_ddeg, int kmh);
int racebot_skill_pm(int slot);
int racebot_unstick_ms(void);
int racebot_reverse_ms(void);

/* rally_audio_rules.prn */
int rally_audio_fire_hz_milli(int rpm);
int rally_audio_voices(void);
int rally_audio_hear_dist(void);
int rally_audio_engine_gain_pm(int own, int dist, int throttle_pm);
int rally_audio_bright_pm(int throttle_pm, int rpm);
int rally_audio_limiter(int rpm);
int rally_audio_skid_gain_pm(int slip, int kmh);
int rally_audio_skid_hz(int surface);
int rally_audio_pop_gain_pm(int throttle_pm, int gear_up);
int rally_audio_beep_hz(int light);
int rally_audio_beep_ms(int light);
int rally_audio_finish_hz(int i);
int rally_audio_finish_ms(int i);

/* brr_tracks.prn */
int brr_pick8(int i, int a, int b, int c, int d, int e, int f, int g, int h);
int brr_track_count(void);
int brr_track_shared(int track);
int brr_track_scene(int track);
int brr_track_point_count(int track);
int brr_track_smooth(int track);
int brr_track_half_width(int track);
int brr_track_laps(int track);
int brr_track_offtrack_dist(int track);
int brr_ring_x(int i);
int brr_ring_z(int i);
int brr_pass_x(int i);
int brr_pass_z(int i);
int brr_pass_y(int i);
int brr_dust_x(int i);
int brr_dust_z(int i);
int brr_dust_y(int i);
int brr_docks_x(int i);
int brr_docks_z(int i);
int brr_track_x(int track, int i);
int brr_track_z(int track, int i);
int brr_track_y(int track, int i);
int brr_track_surface(int track, int at, int dist);
int brr_bot_corner_kmh2(int radius, int grip_pm, int skill_pm);
int brr_bot_brake_kmh2(int ahead, int grip_pm);
int brr_track_launch_permille(int track);
int brr_jump_count(int track);
int brr_jump_at(int i);
int brr_jump_height(int i);
int brr_jump_run(void);
int brr_jump_drop(void);

#endif
