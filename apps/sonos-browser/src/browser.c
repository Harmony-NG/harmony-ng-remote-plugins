#include "hng_app.h"

enum screen { HOME, SEARCH, WAIT, LIST, DETAIL, PLAYING, SENT, FAILED, ERROR };
static enum screen screen;
static hng_app_t app;
static long token, mask;
static int bank, player, players;
static char room[64];
static int pending, page, more, chosen, count;
static uint64_t deadline;
static char titles[4][128], query[7], view[2048];
static const char *section;
static char problem[96];

static void show(enum screen next) {
    screen = next;
    char items[1600] = "";
    switch (next) {
    case HOME:
        strcpy(items, "{\"type\":\"item\",\"id\":\"now\",\"label\":\"Now Playing\"},"
                      "{\"type\":\"item\",\"id\":\"fav\",\"label\":\"Favourites\"},"
                      "{\"type\":\"item\",\"id\":\"list\",\"label\":\"Playlists\"},"
                      "{\"type\":\"item\",\"id\":\"find\",\"label\":\"Search Sonos\"}");
        break;
    case SEARCH: {
        static const char *letters[]={"0","1","2  ABC","3  DEF","4  GHI","5  JKL","6  MNO","7  PQRS","8  TUV","9  WXYZ"};
        if (!bank) {
            snprintf(items,sizeof(items),
                     "{\"type\":\"button\",\"id\":\"a\",\"label\":\"2 - 5    ABC to L\"},"
                     "{\"type\":\"button\",\"id\":\"b\",\"label\":\"6 - 9    M to Z\"},"
                     "{\"type\":\"button\",\"id\":\"c\",\"label\":\"0 or 1\"},"
                     "{\"type\":\"button\",\"id\":\"go\",\"label\":\"Find %s\"},"
                     "{\"type\":\"button\",\"id\":\"del\",\"label\":\"Delete digit\"}",query);
        } else {
            int start=bank==1?2:bank==2?6:0;
            for (int i=start;i<start+(bank==3?2:4);i++)
                snprintf(items+strlen(items),sizeof(items)-strlen(items),
                         "%s{\"type\":\"button\",\"id\":\"%d\",\"label\":\"%s\"}",i==start?"":",",i,letters[i]);
        }
        break;
    }
    case WAIT:
        strcpy(items, "{\"type\":\"progress\",\"value\":-1}");
        break;
    case ERROR:
        snprintf(items, sizeof items, "{\"type\":\"text\",\"text\":\"%s\"},"
                      "{\"type\":\"button\",\"id\":\"retry\",\"label\":\"Retry\"}", problem);
        break;
    case LIST:
        if (!strcmp(section,"Now Playing")) {
            snprintf(items,sizeof items,"{\"type\":\"text\",\"text\":\"%s: %s\"},"
                 "{\"type\":\"text\",\"text\":\"%s\"},{\"type\":\"text\",\"text\":\"%s\"},"
                 "{\"type\":\"button\",\"id\":\"refresh\",\"label\":\"Refresh\"}",
                 room,count?titles[0]:"Unknown",count>1?titles[1]:"",count>2?titles[2]:"");
            if (players>1) strcat(items,",{\"type\":\"button\",\"id\":\"room\",\"label\":\"Next player\"}");
            break;
        }
        if (!count) strcpy(items, "{\"type\":\"text\",\"text\":\"No results\"}");
        for (int i=0; i<count; i++)
            snprintf(items+strlen(items), sizeof(items)-strlen(items),
                     "%s{\"type\":\"item\",\"id\":\"%d\",\"label\":\"%s\"}", i?",":"",i,titles[i]);
        if (players>1) snprintf(items+strlen(items),sizeof(items)-strlen(items),
            ",{\"type\":\"button\",\"id\":\"room\",\"label\":\"Change: %s\"}",room);
        if (more && count) strcat(items,",{\"type\":\"button\",\"id\":\"next\",\"label\":\"More\"}");
        if (page) strcat(items,",{\"type\":\"button\",\"id\":\"prev\",\"label\":\"Previous\"}");
        break;
    case DETAIL:
        snprintf(items,sizeof(items),"{\"type\":\"text\",\"text\":\"%s • %s\"},%s"
                 "{\"type\":\"button\",\"id\":\"return\",\"label\":\"Back to list\"}",titles[chosen],room,
                 mask & (1<<chosen) ? "{\"type\":\"button\",\"id\":\"play\",\"label\":\"Play now (keep queue)\"}," :
                 "{\"type\":\"text\",\"text\":\"Playback unavailable\"},");
        break;
    case PLAYING:
        strcpy(items,"{\"type\":\"text\",\"text\":\"Starting playback...\"}");
        break;
    case SENT:
    case FAILED:
        snprintf(items,sizeof(items),"{\"type\":\"text\",\"text\":\"%s\"},"
                 "{\"type\":\"button\",\"id\":\"reload\",\"label\":\"Refresh list\"}",
                 next==SENT?"Play accepted":problem);
        break;
    }
    snprintf(view,sizeof(view),"{\"title\":\"%s\",\"items\":[%s]}",next==HOME?"Sonos":next==SEARCH && query[0]?query:section,items);
    hng_view(&app,view);
}

static void browse(void) {
    char args[256];
    snprintf(args,sizeof(args),"{\"plugin\":\"sonos-upnp\",\"action\":\"browse\","
             "\"params\":{\"section\":\"%s\",\"page\":%d,\"digits\":\"%s\" ,\"player\":%d}}",section,page,query,player);
    if (!strcmp(section,"Now Playing"))
        snprintf(args,sizeof args,"{\"plugin\":\"sonos-upnp\",\"action\":\"now\",\"params\":{\"player\":%d}}",player);
    pending=hng_hub_call(&app,"plugin.call",args);
    deadline=hng_now_ms()+12000;
    strcpy(problem, pending<0?"Cannot reach hub":"Hub did not reply");
    show(pending<0?ERROR:WAIT);
}

static void reply(const char *json) {
    if ((screen!=WAIT && screen!=PLAYING) || hng_json_num(json,"id",-1)!=pending) return;
    if (screen==PLAYING && hng_json_ok(json) && hng_json_num(json,"playing",0)==1) return show(SENT);
    if (screen==PLAYING && hng_json_ok(json)) return show(FAILED);
    token=hng_json_num(json,"token",0);
    mask=token>0?hng_json_num(json,"mask",0):0;
    if (!hng_json_ok(json)) {
        char reason[64]="";
        hng_json_str(json,"error",reason,sizeof reason);
        for (char *p=reason; *p; p++)
            if (*p<32 || *p=='"' || *p==92 || *p=='@') *p=' ';
        if (screen==PLAYING) {
            if (hng_json_num(json,"code",0)==400 && reason[0])
                snprintf(problem,sizeof problem,"%s",reason);
            return show(FAILED);
        }
        snprintf(problem,sizeof problem,"%s", hng_json_num(json,"code",0)==504 ?
                 "Sonos timed out. Retry" : reason[0]?reason:"Library unavailable");
        return show(ERROR);
    }
    players=hng_json_num(json,"players",1);
    if (!hng_json_str(json,"room",room,sizeof room)) strcpy(room,"Sonos");
    for (char *p=room;*p;p++) if (*p=='"' || *p=='\\' || *p=='@' || (unsigned char)*p<32) *p=' ';
    count=0;
    for (int i=0;i<4;i++) {
        char key[]="t0";
        key[1]+=i;
        if (!hng_json_str(json,key,titles[i],sizeof(titles[i]))) break;
        // SDK returns unescaped text. Keep quotes and controls out of the next JSON view.
        for (char *s=titles[i]; *s; s++)
            if (*s=='"' || *s=='\\' || (unsigned char)*s<32 || (s==titles[i] && *s=='@')) *s=' ';
        count++;
    }
    more=hng_json_num(json,"more",0)==1;
    show(LIST);
}

static bool input(const char *json) {
    char event[16]="",id[16]="";
    hng_json_str(json,"event",event,sizeof(event));
    hng_json_str(json,"id",id,sizeof(id));
    if (!strcmp(event,"back")) {
        if (screen==HOME) return false;
        if (screen==SEARCH && bank) { bank=0; show(SEARCH); return true; }
        show(screen==DETAIL?LIST:screen==LIST && query[0]?SEARCH:HOME);
    } else if (screen==HOME) {
        player=0;
        query[0]=0;
        page=0;
        bank=0;
        if (!strcmp(id,"now")) { section="Now Playing"; browse(); }
        else if (!strcmp(id,"find")) { section="Search"; show(SEARCH); }
        else if (!strcmp(id,"fav") || !strcmp(id,"list")) {
            section=!strcmp(id,"fav")?"Favourites":"Playlists";
            browse();
        }
    } else if (screen==SEARCH && !strcmp(event,"select")) {
        size_t n=strlen(query);
        page=0;
        if (!strcmp(id,"go") && n) { browse(); return true; }
        if (!strcmp(id,"del") && n) query[n-1]=0;
        if (strlen(id)==1 && *id>='a' && *id<='c') bank=*id-'a'+1;
        if (bank && strlen(id)==1 && *id>='0' && *id<='9') {
            bank=0;
            if (n<6) { query[n]=*id; query[n+1]=0; }
            if (strlen(query)==6) { browse(); return true; }
        }
        show(SEARCH);
    } else if (screen==SEARCH && !strcmp(event,"pin")) {
        page=0;
        if (hng_json_str(json,"value",query,sizeof(query)) && query[0] &&
            strspn(query,"0123456789")==strlen(query)) browse();
    } else if (screen==LIST) {
        if (!strcmp(id,"room") && players>1) { player=(player+1)%players; browse(); }
        else if (!strcmp(section,"Now Playing")) { if (!strcmp(id,"refresh")) browse(); }
        else if (!strcmp(id,"next") && more) { page++; browse(); }
        else if (!strcmp(id,"prev") && page) { page--; browse(); }
        else if (strlen(id)==1 && *id>='0' && *id<'0'+count) { chosen=*id-'0'; show(DETAIL); }
    } else if (screen==DETAIL) {
        if (!strcmp(id,"play") && (mask & (1<<chosen))) {
            char args[180];
            snprintf(args,sizeof(args),"{\"plugin\":\"sonos-upnp\",\"action\":\"play\","
                     "\"params\":{\"row\":%d,\"token\":%ld}}",chosen,token);
            mask=0;
            pending=hng_hub_call(&app,"plugin.call",args);
            deadline=hng_now_ms()+12000;
            strcpy(problem,pending<0?"Cannot reach hub":"Check queue before retry");
            show(pending<0?FAILED:PLAYING);
        } else show(LIST);
    } else if ((screen==SENT || screen==FAILED) && !strcmp(id,"reload")) browse();
    else if (screen==ERROR && !strcmp(id,"retry")) browse();
    return true;
}

int main(int argc,char **argv) {
    if (hng_check(argc,argv)) return 0;
    if (hng_open(&app)) return 1;
    show(HOME);
    for (;;) {
        hng_event_t ev;
        if (hng_poll(&app,&ev,200)<0 || ev.type==HNG_EV_STOP) break;
        if (ev.type==HNG_EV_HUB) reply(ev.json);
        if (ev.type==HNG_EV_VIEW && !input(ev.json)) break;
        if (ev.type==HNG_EV_RESUME) hng_view(&app,view);
        if (screen==PLAYING && hng_now_ms()>deadline) show(FAILED);
        if (screen==WAIT && hng_now_ms()>deadline) show(ERROR);
    }
    hng_close(&app);
    return 0;
}
