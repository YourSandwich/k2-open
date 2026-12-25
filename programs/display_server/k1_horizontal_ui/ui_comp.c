/* SquareLine Studio's components: a component gives its children by their number. No page uses one.
 * Part of display-server 1.1.8.0 (0x11fe00-0x11ff74), 1:1 reference; stock does not name the file. GPLv3. */
#include "ui_comp.h"

typedef struct {
    uint32_t index;
    lv_obj_t *child;
} ChildQuestion;

uint32_t LV_EVENT_GET_COMP_CHILD;

lv_obj_t *GetComponentChild(lv_obj_t *component, uint32_t index)
{
    ChildQuestion question;
    question.child = NULL;
    question.index = index;
    lv_event_send(component, LV_EVENT_GET_COMP_CHILD, &question);
    return question.child;
}

static void AnswerChild(lv_event_t *e)
{
    lv_obj_t **children = lv_event_get_user_data(e);
    ChildQuestion *question = lv_event_get_param(e);
    question->child = children[question->index];
}

static void FreeChildren(lv_event_t *e)
{
    lv_obj_t **children = lv_event_get_user_data(e);
    lv_mem_free(children);
}

lv_obj_t *CreateSwitchComponent(lv_obj_t *parent)
{
    lv_obj_t *component = lv_switch_create(parent);
    lv_obj_set_width(component, 50);
    lv_obj_set_height(component, 25);
    lv_obj_set_align(component, LV_ALIGN_CENTER);
    lv_obj_t **children = lv_mem_alloc(sizeof(lv_obj_t *));
    children[0] = component;
    lv_obj_add_event_cb(component, AnswerChild, LV_EVENT_GET_COMP_CHILD, children);
    lv_obj_add_event_cb(component, FreeChildren, LV_EVENT_DELETE, children);
    return component;
}
