/* qLibc's qlist.c of 2015, cut down to what stock 1.1.8.0's audio-server holds of it (0x15994-0x16100); qlist.h says
 * what differs. The folder's name is made up. (C) 2010-2015 Seungyoung Kim, BSD-2-Clause: LICENSE.qLibc. */
#include "qlist.h"

#include <errno.h>
#include <string.h>

static qlist_obj_t *get_obj(qlist_t *list, int index);
static bool remove_obj(qlist_t *list, qlist_obj_t *obj);

qlist_t *qlist(int options)
{
    qlist_t *list = (qlist_t *)calloc(1, sizeof(qlist_t));
    if (list == NULL) {
        errno = ENOMEM;
        return NULL;
    }
    if (options & QLIST_THREADSAFE) {
        Q_MUTEX_NEW(132, list->qmutex, true);
        if (list->qmutex == NULL) {
            errno = ENOMEM;
            qlist_release(list);
            return NULL;
        }
    }
    return list;
}

size_t qlist_setsize(qlist_t *list, size_t max)
{
    qlist_lock(list);
    size_t old = list->max;
    list->max = max;
    qlist_unlock(list);
    return old;
}

bool qlist_addlast(qlist_t *list, const void *data, size_t size)
{
    return qlist_addat(list, -1, data, size);
}

bool qlist_addat(qlist_t *list, int index, const void *data, size_t size)
{
    if (data == NULL || size <= 0) {
        errno = EINVAL;
        return false;
    }
    qlist_lock(list);
    if (list->max > 0 && list->num >= list->max) {
        errno = ENOBUFS;
        qlist_unlock(list);
        return false;
    }
    if (index < 0) {
        index = (list->num + index) + 1;
    }
    if (index < 0 || (size_t)index > list->num) {
        qlist_unlock(list);
        errno = ERANGE;
        return false;
    }
    void *dup_data = malloc(size);
    if (dup_data == NULL) {
        qlist_unlock(list);
        errno = ENOMEM;
        return false;
    }
    memcpy(dup_data, data, size);
    qlist_obj_t *obj = (qlist_obj_t *)malloc(sizeof(qlist_obj_t));
    if (obj == NULL) {
        qlist_release(dup_data);
        qlist_unlock(list);
        errno = ENOMEM;
        return false;
    }
    obj->data = dup_data;
    obj->size = size;
    obj->prev = NULL;
    obj->next = NULL;
    if (index == 0) {
        obj->next = list->first;
        if (obj->next != NULL) {
            obj->next->prev = obj;
        }
        list->first = obj;
        if (list->last == NULL) {
            list->last = obj;
        }
    } else if ((size_t)index == list->num) {
        obj->prev = list->last;
        if (obj->prev != NULL) {
            obj->prev->next = obj;
        }
        list->last = obj;
        if (list->first == NULL) {
            list->first = obj;
        }
    } else {
        qlist_obj_t *tgt = get_obj(list, index);
        if (tgt == NULL) {
            qlist_release(dup_data);
            qlist_release(obj);
            qlist_unlock(list);
            errno = EAGAIN;
            return false;
        }
        tgt->prev->next = obj;
        obj->prev = tgt->prev;
        obj->next = tgt;
        tgt->prev = obj;
    }
    list->datasum += size;
    list->num++;
    qlist_unlock(list);
    return true;
}

void *qlist_popfirst(qlist_t *list, size_t *size)
{
    return qlist_popat(list, 0, size);
}

bool qlist_removefirst(qlist_t *list)
{
    return qlist_removeat(list, 0);
}

bool qlist_removeat(qlist_t *list, int index)
{
    qlist_lock(list);
    qlist_obj_t *obj = get_obj(list, index);
    if (obj == NULL) {
        qlist_unlock(list);
        return false;
    }
    bool ret = remove_obj(list, obj);
    qlist_unlock(list);
    return ret;
}

size_t qlist_size(qlist_t *list)
{
    return list->num;
}

size_t qlist_datasize(qlist_t *list)
{
    return list->datasum;
}

void qlist_clear(qlist_t *list)
{
    qlist_lock(list);
    qlist_obj_t *obj;
    for (obj = list->first; obj;) {
        qlist_obj_t *next = obj->next;
        qlist_release(obj->data);
        qlist_release(obj);
        obj = next;
    }
    list->num = 0;
    list->datasum = 0;
    list->first = NULL;
    list->last = NULL;
    qlist_unlock(list);
}

void qlist_lock(qlist_t *list)
{
    Q_MUTEX_ENTER(453, list->qmutex);
}

void qlist_unlock(qlist_t *list)
{
    Q_MUTEX_LEAVE(462, list->qmutex);
}

void qlist_free(qlist_t *list)
{
    qlist_clear(list);
    Q_MUTEX_DESTROY(472, list->qmutex);
    qlist_release(list);
}

void *qlist_popat(qlist_t *list, int index, size_t *size)
{
    qlist_lock(list);
    qlist_obj_t *obj = get_obj(list, index);
    if (obj == NULL) {
        qlist_unlock(list);
        return NULL;
    }
    void *data = malloc(obj->size);
    if (data == NULL) {
        qlist_unlock(list);
        errno = ENOMEM;
        return NULL;
    }
    memcpy(data, obj->data, obj->size);
    if (size != NULL) {
        *size = obj->size;
    }
    if (remove_obj(list, obj) == false) {
        qlist_release(data);
        data = NULL;
    }
    qlist_unlock(list);
    return data;
}

static qlist_obj_t *get_obj(qlist_t *list, int index)
{
    if (index < 0) {
        index = list->num + index;
    }
    if ((size_t)index >= list->num) {
        errno = ERANGE;
        return NULL;
    }
    /* From the nearer end. */
    bool backward;
    qlist_obj_t *obj;
    int listidx;
    if ((size_t)index < list->num / 2) {
        backward = false;
        obj = list->first;
        listidx = 0;
    } else {
        backward = true;
        obj = list->last;
        listidx = list->num - 1;
    }
    while (obj != NULL) {
        if (listidx == index) {
            return obj;
        }
        if (backward == false) {
            obj = obj->next;
            listidx++;
        } else {
            obj = obj->prev;
            listidx--;
        }
    }
    errno = ENOENT;
    return NULL;
}

static bool remove_obj(qlist_t *list, qlist_obj_t *obj)
{
    if (obj == NULL) {
        return false;
    }
    if (obj->prev == NULL) {
        list->first = obj->next;
    } else {
        obj->prev->next = obj->next;
    }
    if (obj->next == NULL) {
        list->last = obj->prev;
    } else {
        obj->next->prev = obj->prev;
    }
    list->datasum -= obj->size;
    list->num--;
    qlist_release(obj->data);
    qlist_release(obj);
    return true;
}

void qlist_release(void *data)
{
    if (data != NULL) {
        free(data);
    }
}
