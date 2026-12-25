/* Styles and the nine sizes of the font out of the printer's file.
 * display-server 1.1.8.0's custom/mystyle.c (0x4b270-0x4db1c), 1:1 reference. GPLv3. */
#include "mystyle.h"

#include "FileManager.h"
#include "logc.h"
#include "stock_data.h"

lv_ft_info_t lv_font14;
lv_ft_info_t lv_font32;
lv_style_t style_text26;
lv_style_t style_box;
lv_ft_info_t lv_font30;
lv_ft_info_t lv_font24;
lv_ft_info_t lv_font18;
lv_ft_info_t lv_font25;
lv_ft_info_t lv_font22;
lv_ft_info_t lv_font20;
lv_ft_info_t lv_font28;

/* Made and never used: the pages set their styles themselves. The names say colour and radius. */
lv_style_t stylePage;
lv_style_t mystyleStyleImage;
lv_style_t styleImageHalf;
lv_style_t styleDark10;
lv_style_t styleGreen10Framed;
lv_style_t styleBlack20;
lv_style_t styleDark34Framed;
lv_style_t styleSlate10;
lv_style_t styleGrey10;
lv_style_t styleDarkBlue40;
lv_style_t styleGrey40;
lv_style_t styleGrey5;
lv_style_t styleClear5;
lv_style_t styleGreen34;
lv_style_t styleDark34;
lv_style_t styleText34White;
lv_style_t styleText34Orange;
lv_style_t styleText26White;
lv_style_t styleText26Green;
lv_style_t styleText29White;
lv_style_t styleText26Black;
lv_style_t styleText29Green;
lv_style_t styleText26Grey;
lv_style_t styleShade20;
lv_style_t styleGreen10;
lv_style_t styleTextBlue;
lv_style_t styleWhite6;
lv_style_t styleGreenHalf32;
lv_style_t styleClear32;
lv_style_t styleList;
lv_style_t styleListDark;
lv_style_t styleListClear;

static void LoadFonts(void);

void MyStyleInit(void)
{
    lv_style_init(&stylePage);
    lv_style_reset(&stylePage);
    lv_style_set_radius(&stylePage, 0);
    lv_style_set_bg_color(&stylePage, lv_color_make(41, 41, 44));
    lv_style_set_bg_grad_color(&stylePage, lv_color_make(41, 41, 44));
    lv_style_set_bg_grad_dir(&stylePage, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&stylePage, 255);
    lv_style_set_border_color(&stylePage, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&stylePage, 0);
    lv_style_set_border_opa(&stylePage, 255);
    lv_style_set_pad_left(&stylePage, 0);
    lv_style_set_pad_right(&stylePage, 0);
    lv_style_set_pad_top(&stylePage, 0);
    lv_style_set_pad_bottom(&stylePage, 0);

    lv_style_init(&style_box);
    lv_style_reset(&style_box);
    lv_style_set_radius(&style_box, 6);
    lv_style_set_bg_color(&style_box, lv_color_make(5, 5, 5));
    lv_style_set_bg_grad_color(&style_box, lv_color_make(5, 5, 5));
    lv_style_set_bg_grad_dir(&style_box, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_box, 150);
    lv_style_set_border_color(&style_box, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&style_box, 0);
    lv_style_set_border_opa(&style_box, 255);
    lv_style_set_pad_left(&style_box, 0);
    lv_style_set_pad_right(&style_box, 0);
    lv_style_set_pad_top(&style_box, 0);
    lv_style_set_pad_bottom(&style_box, 0);

    lv_style_init(&mystyleStyleImage);
    lv_style_reset(&mystyleStyleImage);
    lv_style_set_img_recolor(&mystyleStyleImage, lv_color_make(255, 255, 255));
    lv_style_set_img_recolor_opa(&mystyleStyleImage, 0);
    lv_style_set_img_opa(&mystyleStyleImage, 255);

    lv_style_init(&styleImageHalf);
    lv_style_reset(&styleImageHalf);
    lv_style_set_img_recolor(&styleImageHalf, lv_color_make(23, 204, 95));
    lv_style_set_img_recolor_opa(&styleImageHalf, 0);
    lv_style_set_img_opa(&styleImageHalf, 130);

    lv_style_init(&styleDark10);
    lv_style_reset(&styleDark10);
    lv_style_set_radius(&styleDark10, 10);
    lv_style_set_bg_color(&styleDark10, lv_color_make(22, 22, 22));
    lv_style_set_bg_grad_color(&styleDark10, lv_color_make(22, 22, 22));
    lv_style_set_bg_grad_dir(&styleDark10, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleDark10, 255);
    lv_style_set_shadow_color(&styleDark10, lv_color_make(23, 204, 95));
    lv_style_set_shadow_opa(&styleDark10, 255);
    lv_style_set_border_color(&styleDark10, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleDark10, 0);
    lv_style_set_border_opa(&styleDark10, 255);

    lv_style_init(&styleGreen10Framed);
    lv_style_reset(&styleGreen10Framed);
    lv_style_set_radius(&styleGreen10Framed, 10);
    lv_style_set_bg_color(&styleGreen10Framed, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_color(&styleGreen10Framed, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_dir(&styleGreen10Framed, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleGreen10Framed, 255);
    lv_style_set_shadow_color(&styleGreen10Framed, lv_color_make(23, 204, 95));
    lv_style_set_shadow_opa(&styleGreen10Framed, 255);
    lv_style_set_border_color(&styleGreen10Framed, lv_color_make(23, 204, 95));
    lv_style_set_border_width(&styleGreen10Framed, 0);
    lv_style_set_border_opa(&styleGreen10Framed, 255);

    lv_style_init(&style_text26);
    if (style_text26.prop_cnt > 1) {
        lv_style_reset(&style_text26);
    } else {
        lv_style_init(&style_text26);
    }
    lv_style_set_radius(&style_text26, 0);
    lv_style_set_bg_color(&style_text26, lv_color_make(60, 62, 66));
    lv_style_set_bg_grad_color(&style_text26, lv_color_make(60, 62, 66));
    lv_style_set_bg_grad_dir(&style_text26, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&style_text26, 255);
    lv_style_set_border_color(&style_text26, lv_color_make(22, 22, 22));
    lv_style_set_border_width(&style_text26, 0);
    lv_style_set_text_color(&style_text26, lv_color_make(255, 255, 255));
    lv_style_set_text_font(&style_text26, &ui_font_26);

    lv_style_init(&styleBlack20);
    lv_style_reset(&styleBlack20);
    lv_style_set_radius(&styleBlack20, 20);
    lv_style_set_bg_color(&styleBlack20, lv_color_make(0, 0, 0));
    lv_style_set_bg_grad_color(&styleBlack20, lv_color_make(0, 0, 0));
    lv_style_set_bg_grad_dir(&styleBlack20, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleBlack20, 255);
    lv_style_set_shadow_color(&styleBlack20, lv_color_make(23, 204, 95));
    lv_style_set_shadow_opa(&styleBlack20, 0);
    lv_style_set_border_color(&styleBlack20, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleBlack20, 0);
    lv_style_set_text_color(&styleBlack20, lv_color_make(255, 255, 255));
    lv_style_set_text_font(&styleBlack20, &ui_font_29);

    lv_style_init(&styleDark34Framed);
    lv_style_reset(&styleDark34Framed);
    lv_style_set_radius(&styleDark34Framed, 34);
    lv_style_set_bg_color(&styleDark34Framed, lv_color_make(22, 22, 22));
    lv_style_set_bg_grad_color(&styleDark34Framed, lv_color_make(22, 22, 22));
    lv_style_set_bg_grad_dir(&styleDark34Framed, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleDark34Framed, 255);
    lv_style_set_shadow_color(&styleDark34Framed, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleDark34Framed, 0);
    lv_style_set_border_color(&styleDark34Framed, lv_color_make(255, 255, 255));
    lv_style_set_border_width(&styleDark34Framed, 2);
    lv_style_set_border_opa(&styleDark34Framed, 255);

    lv_style_init(&styleSlate10);
    lv_style_reset(&styleSlate10);
    lv_style_set_radius(&styleSlate10, 10);
    lv_style_set_bg_color(&styleSlate10, lv_color_make(76, 80, 87));
    lv_style_set_bg_grad_color(&styleSlate10, lv_color_make(76, 80, 87));
    lv_style_set_bg_grad_dir(&styleSlate10, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleSlate10, 255);
    lv_style_set_shadow_color(&styleSlate10, lv_color_make(23, 204, 95));
    lv_style_set_shadow_opa(&styleSlate10, 0);
    lv_style_set_border_color(&styleSlate10, lv_color_make(22, 22, 22));
    lv_style_set_border_width(&styleSlate10, 0);
    lv_style_set_border_opa(&styleSlate10, 255);

    lv_style_init(&styleGrey10);
    lv_style_reset(&styleGrey10);
    lv_style_set_radius(&styleGrey10, 10);
    lv_style_set_bg_color(&styleGrey10, lv_color_make(79, 79, 79));
    lv_style_set_bg_grad_color(&styleGrey10, lv_color_make(79, 79, 79));
    lv_style_set_bg_grad_dir(&styleGrey10, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleGrey10, 255);
    lv_style_set_shadow_color(&styleGrey10, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleGrey10, 0);
    lv_style_set_border_color(&styleGrey10, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleGrey10, 0);
    lv_style_set_border_opa(&styleGrey10, 255);

    lv_style_init(&styleDarkBlue40);
    lv_style_reset(&styleDarkBlue40);
    lv_style_set_radius(&styleDarkBlue40, 40);
    lv_style_set_bg_color(&styleDarkBlue40, lv_color_make(22, 22, 22));
    lv_style_set_bg_grad_color(&styleDarkBlue40, lv_color_make(22, 31, 62));
    lv_style_set_bg_grad_dir(&styleDarkBlue40, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleDarkBlue40, 255);
    lv_style_set_shadow_color(&styleDarkBlue40, lv_color_make(23, 204, 95));
    lv_style_set_shadow_opa(&styleDarkBlue40, 255);
    lv_style_set_border_color(&styleDarkBlue40, lv_color_make(22, 22, 22));
    lv_style_set_border_width(&styleDarkBlue40, 0);
    lv_style_set_border_opa(&styleDarkBlue40, 255);

    lv_style_init(&styleGrey40);
    lv_style_reset(&styleGrey40);
    lv_style_set_radius(&styleGrey40, 40);
    lv_style_set_bg_color(&styleGrey40, lv_color_make(79, 79, 79));
    lv_style_set_bg_grad_color(&styleGrey40, lv_color_make(79, 79, 79));
    lv_style_set_bg_grad_dir(&styleGrey40, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleGrey40, 255);
    lv_style_set_shadow_color(&styleGrey40, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleGrey40, 0);
    lv_style_set_border_color(&styleGrey40, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleGrey40, 0);
    lv_style_set_border_opa(&styleGrey40, 255);

    lv_style_init(&styleGrey5);
    lv_style_reset(&styleGrey5);
    lv_style_set_radius(&styleGrey5, 5);
    lv_style_set_bg_color(&styleGrey5, lv_color_make(62, 62, 62));
    lv_style_set_bg_grad_color(&styleGrey5, lv_color_make(62, 62, 62));
    lv_style_set_bg_grad_dir(&styleGrey5, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleGrey5, 255);
    lv_style_set_shadow_color(&styleGrey5, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleGrey5, 0);
    lv_style_set_border_color(&styleGrey5, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleGrey5, 0);
    lv_style_set_border_opa(&styleGrey5, 255);

    lv_style_init(&styleClear5);
    lv_style_reset(&styleClear5);
    lv_style_set_radius(&styleClear5, 5);
    lv_style_set_bg_color(&styleClear5, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_color(&styleClear5, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_dir(&styleClear5, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleClear5, 0);
    lv_style_set_shadow_color(&styleClear5, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleClear5, 0);
    lv_style_set_border_color(&styleClear5, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleClear5, 0);
    lv_style_set_border_opa(&styleClear5, 3);

    lv_style_init(&styleGreen34);
    lv_style_reset(&styleGreen34);
    lv_style_set_radius(&styleGreen34, 34);
    lv_style_set_bg_color(&styleGreen34, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_color(&styleGreen34, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_dir(&styleGreen34, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleGreen34, 255);
    lv_style_set_shadow_color(&styleGreen34, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleGreen34, 0);
    lv_style_set_border_color(&styleGreen34, lv_color_make(255, 255, 255));
    lv_style_set_border_width(&styleGreen34, 0);
    lv_style_set_border_opa(&styleGreen34, 255);

    lv_style_init(&styleDark34);
    lv_style_reset(&styleDark34);
    lv_style_set_radius(&styleDark34, 34);
    lv_style_set_bg_color(&styleDark34, lv_color_make(22, 22, 22));
    lv_style_set_bg_grad_color(&styleDark34, lv_color_make(22, 22, 22));
    lv_style_set_bg_grad_dir(&styleDark34, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleDark34, 255);
    lv_style_set_shadow_color(&styleDark34, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleDark34, 0);
    lv_style_set_border_color(&styleDark34, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleDark34, 0);
    lv_style_set_border_opa(&styleDark34, 255);

    lv_style_init(&styleText34White);
    lv_style_reset(&styleText34White);
    lv_style_set_radius(&styleText34White, 0);
    lv_style_set_bg_color(&styleText34White, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_color(&styleText34White, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_dir(&styleText34White, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleText34White, 0);
    lv_style_set_text_color(&styleText34White, lv_color_make(255, 255, 255));
    lv_style_set_text_font(&styleText34White, &ui_font_34);
    lv_style_set_text_letter_space(&styleText34White, 2);
    lv_style_set_pad_left(&styleText34White, 0);
    lv_style_set_pad_right(&styleText34White, 0);
    lv_style_set_pad_top(&styleText34White, 0);
    lv_style_set_pad_bottom(&styleText34White, 0);

    lv_style_init(&styleText34Orange);
    lv_style_reset(&styleText34Orange);
    lv_style_set_radius(&styleText34Orange, 0);
    lv_style_set_bg_color(&styleText34Orange, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_color(&styleText34Orange, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_dir(&styleText34Orange, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleText34Orange, 0);
    lv_style_set_text_color(&styleText34Orange, lv_color_make(255, 182, 96));
    lv_style_set_text_font(&styleText34Orange, &ui_font_34);
    lv_style_set_text_letter_space(&styleText34Orange, 2);
    lv_style_set_pad_left(&styleText34Orange, 0);
    lv_style_set_pad_right(&styleText34Orange, 0);
    lv_style_set_pad_top(&styleText34Orange, 0);
    lv_style_set_pad_bottom(&styleText34Orange, 0);

    lv_style_init(&styleText26White);
    lv_style_reset(&styleText26White);
    lv_style_set_radius(&styleText26White, 0);
    lv_style_set_bg_color(&styleText26White, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_color(&styleText26White, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_dir(&styleText26White, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleText26White, 0);
    lv_style_set_text_color(&styleText26White, lv_color_make(255, 255, 255));
    lv_style_set_text_font(&styleText26White, &ui_font_26);
    lv_style_set_text_letter_space(&styleText26White, 2);
    lv_style_set_pad_left(&styleText26White, 0);
    lv_style_set_pad_right(&styleText26White, 0);
    lv_style_set_pad_top(&styleText26White, 0);
    lv_style_set_pad_bottom(&styleText26White, 0);

    lv_style_init(&styleText26Green);
    lv_style_reset(&styleText26Green);
    lv_style_set_radius(&styleText26Green, 0);
    lv_style_set_bg_color(&styleText26Green, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_color(&styleText26Green, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_dir(&styleText26Green, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleText26Green, 0);
    lv_style_set_text_color(&styleText26Green, lv_color_make(23, 204, 95));
    lv_style_set_text_font(&styleText26Green, &ui_font_26);
    lv_style_set_text_letter_space(&styleText26Green, 2);
    lv_style_set_pad_left(&styleText26Green, 0);
    lv_style_set_pad_right(&styleText26Green, 0);
    lv_style_set_pad_top(&styleText26Green, 0);
    lv_style_set_pad_bottom(&styleText26Green, 0);

    lv_style_init(&styleText29White);
    lv_style_reset(&styleText29White);
    lv_style_set_radius(&styleText29White, 0);
    lv_style_set_bg_color(&styleText29White, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_color(&styleText29White, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_dir(&styleText29White, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleText29White, 0);
    lv_style_set_shadow_opa(&styleText29White, 0);
    lv_style_set_border_width(&styleText29White, 0);
    lv_style_set_text_color(&styleText29White, lv_color_make(255, 255, 255));
    lv_style_set_text_font(&styleText29White, &ui_font_29);
    lv_style_set_text_letter_space(&styleText29White, 2);
    lv_style_set_pad_left(&styleText29White, 0);
    lv_style_set_pad_right(&styleText29White, 0);
    lv_style_set_pad_top(&styleText29White, 0);
    lv_style_set_pad_bottom(&styleText29White, 0);

    lv_style_init(&styleText26Black);
    lv_style_reset(&styleText26Black);
    lv_style_set_radius(&styleText26Black, 0);
    lv_style_set_bg_color(&styleText26Black, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_color(&styleText26Black, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_dir(&styleText26Black, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleText26Black, 0);
    lv_style_set_text_color(&styleText26Black, lv_color_make(0, 0, 0));
    lv_style_set_text_font(&styleText26Black, &ui_font_26);
    lv_style_set_text_letter_space(&styleText26Black, 2);
    lv_style_set_pad_left(&styleText26Black, 0);
    lv_style_set_pad_right(&styleText26Black, 0);
    lv_style_set_pad_top(&styleText26Black, 0);
    lv_style_set_pad_bottom(&styleText26Black, 0);

    lv_style_init(&styleText29Green);
    lv_style_reset(&styleText29Green);
    lv_style_set_radius(&styleText29Green, 0);
    lv_style_set_bg_color(&styleText29Green, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_color(&styleText29Green, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_dir(&styleText29Green, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleText29Green, 0);
    lv_style_set_text_color(&styleText29Green, lv_color_make(23, 204, 95));
    lv_style_set_text_font(&styleText29Green, &ui_font_29);
    lv_style_set_text_letter_space(&styleText29Green, 2);
    lv_style_set_pad_left(&styleText29Green, 0);
    lv_style_set_pad_right(&styleText29Green, 0);
    lv_style_set_pad_top(&styleText29Green, 0);
    lv_style_set_pad_bottom(&styleText29Green, 0);

    lv_style_init(&styleText26Grey);
    lv_style_reset(&styleText26Grey);
    lv_style_set_radius(&styleText26Grey, 0);
    lv_style_set_bg_color(&styleText26Grey, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_color(&styleText26Grey, lv_color_make(33, 149, 246));
    lv_style_set_bg_grad_dir(&styleText26Grey, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleText26Grey, 0);
    lv_style_set_text_color(&styleText26Grey, lv_color_make(121, 121, 121));
    lv_style_set_text_font(&styleText26Grey, &ui_font_26);
    lv_style_set_text_letter_space(&styleText26Grey, 2);
    lv_style_set_pad_left(&styleText26Grey, 0);
    lv_style_set_pad_right(&styleText26Grey, 0);
    lv_style_set_pad_top(&styleText26Grey, 0);
    lv_style_set_pad_bottom(&styleText26Grey, 0);

    lv_style_init(&styleShade20);
    lv_style_reset(&styleShade20);
    lv_style_set_radius(&styleShade20, 20);
    lv_style_set_bg_color(&styleShade20, lv_color_make(43, 43, 43));
    lv_style_set_bg_grad_color(&styleShade20, lv_color_make(43, 43, 43));
    lv_style_set_bg_grad_dir(&styleShade20, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleShade20, 60);
    lv_style_set_pad_left(&styleShade20, 0);
    lv_style_set_pad_right(&styleShade20, 0);
    lv_style_set_pad_top(&styleShade20, 0);
    lv_style_set_pad_bottom(&styleShade20, 0);

    lv_style_init(&styleGreen10);
    lv_style_reset(&styleGreen10);
    lv_style_set_radius(&styleGreen10, 10);
    lv_style_set_bg_color(&styleGreen10, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_color(&styleGreen10, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_dir(&styleGreen10, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleGreen10, 255);

    lv_style_init(&styleTextBlue);
    lv_style_reset(&styleTextBlue);
    lv_style_set_radius(&styleTextBlue, 6);
    lv_style_set_bg_color(&styleTextBlue, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_color(&styleTextBlue, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_dir(&styleTextBlue, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleTextBlue, 0);
    lv_style_set_text_color(&styleTextBlue, lv_color_make(13, 48, 85));
    lv_style_set_text_letter_space(&styleTextBlue, 0);

    lv_style_init(&styleWhite6);
    lv_style_reset(&styleWhite6);
    lv_style_set_radius(&styleWhite6, 6);
    lv_style_set_bg_color(&styleWhite6, lv_color_make(255, 255, 255));
    lv_style_set_bg_grad_color(&styleWhite6, lv_color_make(255, 255, 255));
    lv_style_set_bg_grad_dir(&styleWhite6, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleWhite6, 255);
    lv_style_set_border_color(&styleWhite6, lv_color_make(33, 149, 246));
    lv_style_set_border_width(&styleWhite6, 2);

    lv_style_init(&styleGreenHalf32);
    lv_style_reset(&styleGreenHalf32);
    lv_style_set_radius(&styleGreenHalf32, 32);
    lv_style_set_bg_color(&styleGreenHalf32, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_color(&styleGreenHalf32, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_dir(&styleGreenHalf32, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleGreenHalf32, 73);
    lv_style_set_shadow_color(&styleGreenHalf32, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleGreenHalf32, 0);
    lv_style_set_border_color(&styleGreenHalf32, lv_color_make(23, 204, 95));
    lv_style_set_border_width(&styleGreenHalf32, 2);
    lv_style_set_border_opa(&styleGreenHalf32, 255);

    lv_style_init(&styleClear32);
    lv_style_reset(&styleClear32);
    lv_style_set_radius(&styleClear32, 32);
    lv_style_set_bg_color(&styleClear32, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_color(&styleClear32, lv_color_make(23, 204, 95));
    lv_style_set_bg_grad_dir(&styleClear32, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleClear32, 0);
    lv_style_set_shadow_color(&styleClear32, lv_color_make(33, 149, 246));
    lv_style_set_shadow_opa(&styleClear32, 0);
    lv_style_set_border_color(&styleClear32, lv_color_make(23, 204, 95));
    lv_style_set_border_width(&styleClear32, 0);
    lv_style_set_border_opa(&styleClear32, 255);

    lv_style_init(&styleList);
    lv_style_set_radius(&styleList, 0);
    lv_style_set_bg_color(&styleList, lv_color_make(35, 36, 38));
    lv_style_set_bg_grad_color(&styleList, lv_color_make(35, 36, 38));
    lv_style_set_bg_grad_dir(&styleList, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleList, 255);
    lv_style_set_text_color(&styleList, lv_color_make(255, 255, 255));
    lv_style_set_text_letter_space(&styleList, 0);
    lv_style_set_pad_left(&styleList, 0);
    lv_style_set_pad_right(&styleList, 0);
    lv_style_set_pad_top(&styleList, 0);
    lv_style_set_pad_bottom(&styleList, 0);

    lv_style_init(&styleListDark);
    lv_style_set_radius(&styleListDark, 0);
    lv_style_set_bg_color(&styleListDark, lv_color_make(28, 28, 30));
    lv_style_set_bg_grad_color(&styleListDark, lv_color_make(28, 28, 30));
    lv_style_set_bg_grad_dir(&styleListDark, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleListDark, 255);
    lv_style_set_text_color(&styleListDark, lv_color_make(255, 255, 255));
    lv_style_set_text_letter_space(&styleListDark, 0);
    lv_style_set_pad_left(&styleListDark, 0);
    lv_style_set_pad_right(&styleListDark, 0);
    lv_style_set_pad_top(&styleListDark, 0);
    lv_style_set_pad_bottom(&styleListDark, 0);

    lv_style_init(&styleListClear);
    lv_style_set_radius(&styleListClear, 0);
    lv_style_set_bg_color(&styleListClear, lv_color_make(35, 36, 38));
    lv_style_set_bg_grad_color(&styleListClear, lv_color_make(35, 36, 38));
    lv_style_set_bg_grad_dir(&styleListClear, LV_GRAD_DIR_VER);
    lv_style_set_bg_opa(&styleListClear, 0);
    lv_style_set_text_color(&styleListClear, lv_color_make(255, 255, 255));
    lv_style_set_text_letter_space(&styleListClear, 0);
    lv_style_set_pad_left(&styleListClear, 0);
    lv_style_set_pad_right(&styleListClear, 0);
    lv_style_set_pad_top(&styleListClear, 0);
    lv_style_set_pad_bottom(&styleListClear, 0);
    LoadFonts();
}

static void LoadFonts(void)
{
    lv_font14.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font14.weight = 14;
    lv_font14.style = 0;
    lv_font14.mem = NULL;
    if (!lv_ft_font_init(&lv_font14)) {
        logcImpl(3, "custom/mystyle.c:523", "lv_font14 init failed.");
    }
    lv_font14.font->base_line += 2;
    lv_font14.font->line_height -= 3;

    lv_font18.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font18.weight = 18;
    lv_font18.style = 0;
    lv_font18.mem = NULL;
    if (!lv_ft_font_init(&lv_font18)) {
        logcImpl(3, "custom/mystyle.c:533", "lv_font18 init failed.");
    }
    lv_font18.font->base_line += 2;
    lv_font18.font->line_height -= 3;

    lv_font20.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font20.weight = 20;
    lv_font20.style = 0;
    lv_font20.mem = NULL;
    if (!lv_ft_font_init(&lv_font20)) {
        logcImpl(3, "custom/mystyle.c:543", "lv_font22 init failed.");
    }
    lv_font20.font->base_line += 2;
    lv_font20.font->line_height -= 4;

    lv_font22.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font22.weight = 22;
    lv_font22.style = 0;
    lv_font22.mem = NULL;
    if (!lv_ft_font_init(&lv_font22)) {
        logcImpl(3, "custom/mystyle.c:553", "lv_font22 init failed.");
    }
    lv_font22.font->base_line += 3;
    lv_font22.font->line_height -= 6;

    lv_font24.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font24.weight = 24;
    lv_font24.style = 0;
    lv_font24.mem = NULL;
    if (!lv_ft_font_init(&lv_font24)) {
        logcImpl(3, "custom/mystyle.c:563", "lv_font24 init failed.");
    }
    lv_font24.font->base_line += 3;
    lv_font24.font->line_height -= 7;

    lv_font25.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font25.weight = 25;
    lv_font25.style = 0;
    lv_font25.mem = NULL;
    if (!lv_ft_font_init(&lv_font25)) {
        logcImpl(3, "custom/mystyle.c:573", "lv_font25 init failed.");
    }
    lv_font25.font->base_line += 3;
    lv_font25.font->line_height -= 9;

    lv_font28.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font28.weight = 28;
    lv_font28.style = 0;
    lv_font28.mem = NULL;
    if (!lv_ft_font_init(&lv_font28)) {
        logcImpl(3, "custom/mystyle.c:591", "lv_font28 init failed.");
    }
    lv_font28.font->base_line += 3;
    lv_font28.font->line_height -= 6;

    lv_font30.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font30.weight = 30;
    lv_font30.style = 0;
    lv_font30.mem = NULL;
    if (!lv_ft_font_init(&lv_font30)) {
        logcImpl(3, "custom/mystyle.c:601", "lv_font30 init failed.");
    }
    lv_font30.font->base_line += 4;
    lv_font30.font->line_height -= 9;

    lv_font32.name = FileManagerGetDefaultSourceHanSansCNNormalPath();
    lv_font32.weight = 32;
    lv_font32.style = 0;
    lv_font32.mem = NULL;
    if (!lv_ft_font_init(&lv_font32)) {
        logcImpl(3, "custom/mystyle.c:611", "lv_font32 init failed.");
    }
    lv_font32.font->base_line += 6;
    lv_font32.font->line_height -= 9;
}
