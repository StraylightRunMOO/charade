#include "charade.h"
#include "minitest.h"
#include <stdlib.h>

static charade_status feed(charade_input_parser *p, const char *bytes, size_t len,
                         charade_msg *messages, size_t cap, size_t *written)
{
    return charade_input_feed(p,bytes,len,messages,cap,written);
}

static int test_plain_and_control_keys(void)
{
    charade_input_parser p;
    charade_msg messages[8];
    size_t n = 0u;
    charade_input_init(&p);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"a\r\t\x01",4u,messages,8u,&n));
    CHARADE_CHECK_EQ(4u,n);
    CHARADE_CHECK(messages[0].type == CHARADE_MSG_KEY && messages[0].as.key.rune == 'a');
    CHARADE_CHECK_EQ(CHARADE_KEY_ENTER,messages[1].as.key.code);
    CHARADE_CHECK_EQ(CHARADE_KEY_TAB,messages[2].as.key.code);
    CHARADE_CHECK(messages[3].as.key.rune == 'a' && messages[3].as.key.mods == CHARADE_MOD_CTRL);
    return 0;
}

static int test_split_utf8_and_alt(void)
{
    charade_input_parser p;
    charade_msg messages[4];
    size_t n;
    charade_input_init(&p);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\xe2",1u,messages,4u,&n));
    CHARADE_CHECK_EQ(0u,n);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\x82",1u,messages,4u,&n));
    CHARADE_CHECK_EQ(0u,n);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\xac",1u,messages,4u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(0x20acu,messages[0].as.key.rune);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\033x",2u,messages,4u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK(messages[0].as.key.rune == 'x' && messages[0].as.key.mods == CHARADE_MOD_ALT);
    return 0;
}

static int test_csi_ss3_and_modifiers(void)
{
    charade_input_parser p;
    charade_msg messages[8];
    size_t n;
    charade_input_init(&p);
    static const char keys[] = "\033[A\033[1;5C\033[3~\033OP";
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,keys,sizeof(keys)-1u,messages,8u,&n));
    CHARADE_CHECK_EQ(4u,n);
    CHARADE_CHECK_EQ(CHARADE_KEY_UP,messages[0].as.key.code);
    CHARADE_CHECK_EQ(CHARADE_KEY_RIGHT,messages[1].as.key.code);
    CHARADE_CHECK_EQ(CHARADE_MOD_CTRL,messages[1].as.key.mods);
    CHARADE_CHECK_EQ(CHARADE_KEY_DELETE,messages[2].as.key.code);
    CHARADE_CHECK_EQ(CHARADE_KEY_F1,messages[3].as.key.code);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\033[24~\033[Z",8u,messages,8u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK_EQ(CHARADE_KEY_F12,messages[0].as.key.code);
    CHARADE_CHECK_EQ(CHARADE_KEY_BACKTAB,messages[1].as.key.code);
    return 0;
}

static int test_sgr_mouse_and_focus(void)
{
    charade_input_parser p;
    charade_msg messages[4];
    size_t n;
    static const char mouse[] = "\033[<64;12;7M";
    charade_input_init(&p);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,mouse,sizeof(mouse)-1u,messages,4u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(CHARADE_MSG_MOUSE,messages[0].type);
    CHARADE_CHECK_EQ(CHARADE_MOUSE_WHEEL,messages[0].as.mouse.kind);
    CHARADE_CHECK_EQ(11,messages[0].as.mouse.x);
    CHARADE_CHECK_EQ(6,messages[0].as.mouse.y);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\033[I\033[O",6u,messages,4u,&n));
    CHARADE_CHECK_EQ(2u,n);
    CHARADE_CHECK(messages[0].as.focus.focused && !messages[1].as.focus.focused);
    return 0;
}

static int test_bracketed_paste_split_and_literal_escape(void)
{
    charade_input_parser p;
    charade_msg messages[4];
    size_t n;
    static const char first[] = "\033[200~hello\033x";
    static const char second[] = " world\033[201~";
    charade_input_init(&p);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,first,sizeof(first)-1u,messages,4u,&n));
    CHARADE_CHECK_EQ(0u,n);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,second,sizeof(second)-1u,messages,4u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK_EQ(CHARADE_MSG_PASTE,messages[0].type);
    CHARADE_CHECK_EQ(13u,messages[0].as.paste.len);
    CHARADE_CHECK(memcmp(messages[0].as.paste.bytes,"hello\033x world",13u) == 0);
    CHARADE_CHECK(!messages[0].as.paste.truncated);
    return 0;
}

static int test_paste_truncation(void)
{
    charade_input_parser p;
    charade_msg msg;
    size_t n;
    char bytes[CHARADE_PASTE_CAP + 32u];
    size_t i;
    charade_input_init(&p);
    for (i = 0u; i < sizeof(bytes); ++i) bytes[i] = 'x';
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\033[200~",6u,&msg,1u,&n));
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,bytes,sizeof(bytes),&msg,1u,&n));
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\033[201~",6u,&msg,1u,&n));
    CHARADE_CHECK_EQ(1u,n);
    CHARADE_CHECK(msg.as.paste.truncated && msg.as.paste.len == CHARADE_PASTE_CAP);
    return 0;
}

static int test_escape_flush_and_capacity(void)
{
    charade_input_parser p;
    charade_msg msg;
    size_t n;
    charade_input_init(&p);
    CHARADE_CHECK_EQ(CHARADE_OK,feed(&p,"\033",1u,&msg,1u,&n));
    CHARADE_CHECK_EQ(0u,n);
    CHARADE_CHECK_EQ(CHARADE_OK,charade_input_flush(&p,&msg));
    CHARADE_CHECK_EQ(CHARADE_KEY_ESCAPE,msg.as.key.code);
    CHARADE_CHECK_EQ(CHARADE_AGAIN,charade_input_flush(&p,&msg));
    charade_input_init(&p);
    CHARADE_CHECK_EQ(CHARADE_ERR_CAPACITY,feed(&p,"ab",2u,&msg,1u,&n));
    CHARADE_CHECK_EQ(1u,n);
    return 0;
}

int main(void)
{
    unsigned failures = 0u;
    CHARADE_RUN(test_plain_and_control_keys);
    CHARADE_RUN(test_split_utf8_and_alt);
    CHARADE_RUN(test_csi_ss3_and_modifiers);
    CHARADE_RUN(test_sgr_mouse_and_focus);
    CHARADE_RUN(test_bracketed_paste_split_and_literal_escape);
    CHARADE_RUN(test_paste_truncation);
    CHARADE_RUN(test_escape_flush_and_capacity);
    (void)printf("input: %u failure(s)\n",failures);
    return failures == 0u ? EXIT_SUCCESS : EXIT_FAILURE;
}
