/*
 * calc_gui.c
 * Fork Hesap Makinesi - GTK3 arayuzu (Parent Process)
 *
 * Kullanici bir islem secip sayilari girer ve "Hesapla"ya basar.
 * Parent her istek icin pipe + fork ile yeni bir Child Process olusturur.
 * - Sonuc, pipe hazir oldugunda (g_unix_fd_add) okunur.
 * - Sonlanma durumu, child bittiginde (g_child_watch_add -> waitpid) alinir.
 * Arayuz hesaplama sirasinda donmaz; birden fazla child ayni anda calisabilir.
 *
 * Derleme:  make gui        Calistirma:  make gui-run
 */

#include "calc_ops.h"
#include "calc_worker.h"

#include <gtk/gtk.h>
#include <glib-unix.h>

#include <errno.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/wait.h>
#include <unistd.h>

/* ---- Tablo sutunlari ------------------------------------------------- */
enum {
    COL_ID = 0,
    COL_PID,
    COL_OP,
    COL_INPUT,
    COL_RESULT,
    COL_TIME,
    COL_STATUS,
    COL_COLOR,
    N_COLS
};

#define COLOR_RUNNING "#9a6700"
#define COLOR_OK      "#1a7f37"
#define COLOR_FAIL    "#bc4c00"
#define COLOR_SIGNAL  "#cf222e"

/* ---- Her child icin Parent'in tuttugu kayit -------------------------- */
typedef struct {
    int                  id;
    int                  op;
    double               a, b;
    pid_t                pid;
    int                  fd;            /* pipe okuma ucu, kapaninca -1 */
    gboolean             running;       /* henuz sonlanmadi             */
    gboolean             got_result;
    CalcResult           res;
    GtkTreeRowReference *row;           /* tablodaki satiri             */
} Job;

/* ---- Uygulama durumu ------------------------------------------------- */
static struct {
    GtkWidget    *window;
    GtkWidget    *combo;
    GtkWidget    *entry_a;
    GtkWidget    *entry_b;
    GtkWidget    *label_b;
    GtkWidget    *crash_check;
    GtkWidget    *error_label;
    GtkWidget    *summary_label;
    GtkWidget    *tree;
    GtkWidget    *log_view;
    GtkListStore *store;
    GPtrArray    *jobs;                 /* Job*, indeks = id - 1 */
    int           active, n_ok, n_fail, n_signal;
} app;

/* ===================================================================== */
/*  Yardimci fonksiyonlar                                                */
/* ===================================================================== */

static void log_msg(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *msg = g_strdup_vprintf(fmt, ap);
    va_end(ap);

    GDateTime *now = g_date_time_new_now_local();
    char *stamp = g_date_time_format(now, "%H:%M:%S");
    char *line = g_strdup_printf("%s  %s\n", stamp, msg);

    GtkTextBuffer *buf = gtk_text_view_get_buffer(GTK_TEXT_VIEW(app.log_view));
    GtkTextIter end;
    gtk_text_buffer_get_end_iter(buf, &end);
    gtk_text_buffer_insert(buf, &end, line, -1);
    gtk_text_buffer_get_end_iter(buf, &end);
    gtk_text_buffer_place_cursor(buf, &end);
    gtk_text_view_scroll_mark_onscreen(GTK_TEXT_VIEW(app.log_view),
                                       gtk_text_buffer_get_insert(buf));

    g_free(line);
    g_free(stamp);
    g_date_time_unref(now);
    g_free(msg);
}

static void update_summary(void)
{
    char *text = g_strdup_printf(
        "Çalışan child: %d     Toplam: %u     Başarılı: %d     "
        "Hatalı çıkış: %d     Sinyalle sonlanan: %d",
        app.active, app.jobs->len, app.n_ok, app.n_fail, app.n_signal);
    gtk_label_set_text(GTK_LABEL(app.summary_label), text);
    g_free(text);
}

static void show_error(const char *msg)
{
    gtk_label_set_text(GTK_LABEL(app.error_label), msg ? msg : "");
}

/* Job'un tablodaki satirini bulur (satir silinmisse FALSE). */
static gboolean job_iter(Job *j, GtkTreeIter *it)
{
    if (!j->row)
        return FALSE;
    GtkTreePath *path = gtk_tree_row_reference_get_path(j->row);
    if (!path)
        return FALSE;
    gboolean ok = gtk_tree_model_get_iter(GTK_TREE_MODEL(app.store), it, path);
    gtk_tree_path_free(path);
    return ok;
}

static const char *sig_name(int sig)
{
    switch (sig) {
    case SIGSEGV: return "SIGSEGV";
    case SIGTERM: return "SIGTERM";
    case SIGKILL: return "SIGKILL";
    case SIGABRT: return "SIGABRT";
    case SIGFPE:  return "SIGFPE";
    case SIGINT:  return "SIGINT";
    default:      return "?";
    }
}

/* "3,5" gibi virgullu girdiyi de kabul eden sayi okuyucu */
static gboolean parse_number(const char *text, double *out)
{
    char *copy = g_strstrip(g_strdup(text));
    if (*copy == '\0') {
        g_free(copy);
        return FALSE;
    }
    for (char *p = copy; *p; p++)
        if (*p == ',')
            *p = '.';

    char *end = NULL;
    double v = g_ascii_strtod(copy, &end);
    gboolean ok = (end != copy && *end == '\0');
    g_free(copy);
    if (ok)
        *out = v;
    return ok;
}

/* ===================================================================== */
/*  Child olaylari (GLib ana dongusunden cagrilir)                       */
/* ===================================================================== */

/* Pipe'ta veri var ya da yazan uc kapandi (EOF). */
static gboolean on_pipe_ready(gint fd, GIOCondition cond, gpointer data)
{
    (void)cond;
    Job *j = data;

    j->got_result = calc_read_result(fd, &j->res);
    close(fd);
    j->fd = -1;

    GtkTreeIter it;
    if (job_iter(j, &it)) {
        if (j->got_result) {
            char *t = g_strdup_printf("%.2f", j->res.elapsed_ms);
            gtk_list_store_set(app.store, &it,
                               COL_RESULT, j->res.text,
                               COL_TIME,   t, -1);
            g_free(t);
        } else {
            gtk_list_store_set(app.store, &it,
                               COL_RESULT, "(sonuç gelmedi)",
                               COL_TIME,   "-", -1);
        }
    }

    if (j->got_result)
        log_msg("[Parent] Pipe'tan sonuç alındı  <- PID %d  #%d: %s",
                (int)j->pid, j->id, j->res.text);
    else
        log_msg("[Parent] PID %d pipe'ı kapattı, sonuç GELMEDİ (#%d)",
                (int)j->pid, j->id);

    return G_SOURCE_REMOVE;     /* bu fd'yi artik izleme */
}

/* Child sonlandi. GLib arka planda waitpid() yapip ham durumu verir. */
static void on_child_exit(GPid pid, gint status, gpointer data)
{
    Job *j = data;
    j->running = FALSE;
    app.active--;

    char text[64];
    const char *color;

    if (WIFEXITED(status)) {
        int code = WEXITSTATUS(status);
        if (code == 0) {
            snprintf(text, sizeof(text), "exit(0) – başarılı");
            color = COLOR_OK;
            app.n_ok++;
        } else {
            snprintf(text, sizeof(text), "exit(%d) – hatalı", code);
            color = COLOR_FAIL;
            app.n_fail++;
        }
        log_msg("[Parent] PID %d sonlandı: normal çıkış, kod=%d", (int)pid, code);
    } else if (WIFSIGNALED(status)) {
        int sig = WTERMSIG(status);
        snprintf(text, sizeof(text), "Sinyal %d (%s)", sig, sig_name(sig));
        color = COLOR_SIGNAL;
        app.n_signal++;
        log_msg("[Parent] PID %d sonlandı: SİNYAL %d (%s)",
                (int)pid, sig, strsignal(sig));
    } else {
        snprintf(text, sizeof(text), "bilinmiyor");
        color = COLOR_FAIL;
        app.n_fail++;
    }

    GtkTreeIter it;
    if (job_iter(j, &it))
        gtk_list_store_set(app.store, &it,
                           COL_STATUS, text,
                           COL_COLOR,  color, -1);

    g_spawn_close_pid(pid);     /* Unix'te bir sey yapmaz, tasinabilirlik icin */
    update_summary();
}

/* ===================================================================== */
/*  Yeni child baslatma                                                  */
/* ===================================================================== */

static void start_job(int op, double a, double b, CrashMode crash)
{
    Job *j = g_new0(Job, 1);
    j->id  = (int)app.jobs->len + 1;
    j->op  = op;
    j->a   = a;
    j->b   = b;
    j->fd  = -1;

    if (calc_spawn(j->id, op, a, b, crash, &j->pid, &j->fd) < 0) {
        log_msg("[Parent] HATA: fork/pipe başarısız: %s", g_strerror(errno));
        g_free(j);
        return;
    }
    j->running = TRUE;
    g_ptr_array_add(app.jobs, j);
    app.active++;

    char input[96];
    calc_format_input(op, a, b, input, sizeof(input));

    GtkTreeIter it;
    gtk_list_store_prepend(app.store, &it);     /* en yeni en ustte */
    gtk_list_store_set(app.store, &it,
                       COL_ID,     j->id,
                       COL_PID,    (int)j->pid,
                       COL_OP,     CALC_OPS[op].name,
                       COL_INPUT,  input,
                       COL_RESULT, "…",
                       COL_TIME,   "",
                       COL_STATUS, "Çalışıyor…",
                       COL_COLOR,  COLOR_RUNNING,
                       -1);
    GtkTreePath *path = gtk_tree_model_get_path(GTK_TREE_MODEL(app.store), &it);
    j->row = gtk_tree_row_reference_new(GTK_TREE_MODEL(app.store), path);
    gtk_tree_path_free(path);

    /* Pipe'i ve child'in sonlanmasini ana donguye baglayalim */
    g_unix_fd_add(j->fd, G_IO_IN | G_IO_HUP | G_IO_ERR, on_pipe_ready, j);
    g_child_watch_add(j->pid, on_child_exit, j);

    log_msg("[Parent] Child oluşturuldu -> PID %d  #%d: %s  %s%s",
            (int)j->pid, j->id, CALC_OPS[op].name, input,
            crash == CRASH_SEGV ? "  (çökme testi)" : "");
    update_summary();
}

/* ===================================================================== */
/*  Buton / girdi olaylari                                               */
/* ===================================================================== */

static void on_op_changed(GtkComboBox *combo, gpointer data)
{
    (void)data;
    int op = gtk_combo_box_get_active(combo);
    gboolean needs_b = (op >= 0 && op < OP_COUNT) ? CALC_OPS[op].needs_b : FALSE;
    gtk_widget_set_sensitive(app.entry_b, needs_b);
    gtk_widget_set_sensitive(app.label_b, needs_b);
    show_error(NULL);
}

static void on_calculate(GtkWidget *w, gpointer data)
{
    (void)w;
    (void)data;

    int op = gtk_combo_box_get_active(GTK_COMBO_BOX(app.combo));
    if (op < 0 || op >= OP_COUNT) {
        show_error("Lütfen bir işlem seçin.");
        return;
    }

    double a = 0, b = 0;
    if (!parse_number(gtk_entry_get_text(GTK_ENTRY(app.entry_a)), &a)) {
        show_error("a geçerli bir sayı değil.");
        gtk_widget_grab_focus(app.entry_a);
        return;
    }
    if (CALC_OPS[op].needs_b &&
        !parse_number(gtk_entry_get_text(GTK_ENTRY(app.entry_b)), &b)) {
        show_error("b geçerli bir sayı değil.");
        gtk_widget_grab_focus(app.entry_b);
        return;
    }
    show_error(NULL);

    gboolean crash = gtk_toggle_button_get_active(GTK_TOGGLE_BUTTON(app.crash_check));
    start_job(op, a, b, crash ? CRASH_SEGV : CRASH_NONE);
}

/* Her islem icin ayni anda bir child: en az 4 child'in paralel calismasi */
static void on_run_all(GtkWidget *w, gpointer data)
{
    (void)w;
    (void)data;
    show_error(NULL);
    log_msg("[Parent] ---- Tüm işlemler paralel başlatılıyor (%d child) ----", OP_COUNT);
    for (int op = 0; op < OP_COUNT; op++)
        start_job(op, CALC_OPS[op].demo_a, CALC_OPS[op].demo_b, CRASH_NONE);
}

/* Secili satirdaki child hala calisiyorsa SIGTERM gonder */
static void on_kill_selected(GtkWidget *w, gpointer data)
{
    (void)w;
    (void)data;

    GtkTreeSelection *sel = gtk_tree_view_get_selection(GTK_TREE_VIEW(app.tree));
    GtkTreeModel *model;
    GtkTreeIter it;
    if (!gtk_tree_selection_get_selected(sel, &model, &it)) {
        show_error("Önce tablodan bir satır seçin.");
        return;
    }

    int id = 0;
    gtk_tree_model_get(model, &it, COL_ID, &id, -1);
    if (id < 1 || id > (int)app.jobs->len)
        return;

    Job *j = g_ptr_array_index(app.jobs, id - 1);
    if (!j->running) {
        show_error("Bu child zaten sonlanmış.");
        return;
    }
    show_error(NULL);
    kill(j->pid, SIGTERM);
    log_msg("[Parent] PID %d'ye SIGTERM gönderildi (#%d)", (int)j->pid, j->id);
}

/* Bitmis islerin satirlarini tablodan kaldir */
static void on_clear(GtkWidget *w, gpointer data)
{
    (void)w;
    (void)data;
    for (guint i = 0; i < app.jobs->len; i++) {
        Job *j = g_ptr_array_index(app.jobs, i);
        if (j->running || j->fd >= 0 || !j->row)
            continue;
        GtkTreeIter it;
        if (job_iter(j, &it))
            gtk_list_store_remove(app.store, &it);
        gtk_tree_row_reference_free(j->row);
        j->row = NULL;
    }
    show_error(NULL);
}

/* Pencere kapanirken calisan child'lari sonlandir */
static void on_destroy(GtkWidget *w, gpointer data)
{
    (void)w;
    (void)data;
    for (guint i = 0; i < app.jobs->len; i++) {
        Job *j = g_ptr_array_index(app.jobs, i);
        if (j->running)
            kill(j->pid, SIGTERM);
    }
    gtk_main_quit();
}

/* ===================================================================== */
/*  Arayuzun kurulmasi                                                   */
/* ===================================================================== */

static void add_column(const char *title, int col, gboolean colored, gboolean expand)
{
    GtkCellRenderer *r = gtk_cell_renderer_text_new();
    GtkTreeViewColumn *c;
    if (colored)
        c = gtk_tree_view_column_new_with_attributes(title, r,
                                                     "text", col,
                                                     "foreground", COL_COLOR,
                                                     NULL);
    else
        c = gtk_tree_view_column_new_with_attributes(title, r, "text", col, NULL);
    gtk_tree_view_column_set_resizable(c, TRUE);
    gtk_tree_view_column_set_expand(c, expand);
    gtk_tree_view_append_column(GTK_TREE_VIEW(app.tree), c);
}

static GtkWidget *make_button(const char *label, const char *style, GCallback cb)
{
    GtkWidget *b = gtk_button_new_with_label(label);
    if (style)
        gtk_style_context_add_class(gtk_widget_get_style_context(b), style);
    g_signal_connect(b, "clicked", cb, NULL);
    return b;
}

static void build_ui(void)
{
    app.window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(app.window), "Fork Hesap Makinesi");
    gtk_window_set_default_size(GTK_WINDOW(app.window), 1000, 680);
    g_signal_connect(app.window, "destroy", G_CALLBACK(on_destroy), NULL);

    GtkWidget *root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    gtk_container_set_border_width(GTK_CONTAINER(root), 14);
    gtk_container_add(GTK_CONTAINER(app.window), root);

    /* Baslik */
    GtkWidget *title = gtk_label_new(NULL);
    gtk_label_set_markup(GTK_LABEL(title),
        "<span size='x-large' weight='bold'>Fork Hesap Makinesi</span>\n"
        "<span foreground='#57606a'>Her işlem ayrı bir child process'te "
        "çalışır, sonuç pipe ile parent'a gelir.</span>");
    gtk_label_set_xalign(GTK_LABEL(title), 0.0f);
    gtk_box_pack_start(GTK_BOX(root), title, FALSE, FALSE, 0);

    /* Form */
    GtkWidget *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 8);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 10);
    gtk_box_pack_start(GTK_BOX(root), grid, FALSE, FALSE, 0);

    GtkWidget *lbl_op = gtk_label_new("İşlem:");
    gtk_label_set_xalign(GTK_LABEL(lbl_op), 1.0f);
    app.combo = gtk_combo_box_text_new();
    for (int op = 0; op < OP_COUNT; op++)
        gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(app.combo), CALC_OPS[op].name);
    gtk_widget_set_hexpand(app.combo, TRUE);

    GtkWidget *lbl_a = gtk_label_new("a:");
    gtk_label_set_xalign(GTK_LABEL(lbl_a), 1.0f);
    app.entry_a = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(app.entry_a), "birinci sayı");
    gtk_widget_set_hexpand(app.entry_a, TRUE);

    app.label_b = gtk_label_new("b:");
    gtk_label_set_xalign(GTK_LABEL(app.label_b), 1.0f);
    app.entry_b = gtk_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(app.entry_b), "ikinci sayı");
    gtk_widget_set_hexpand(app.entry_b, TRUE);

    app.crash_check = gtk_check_button_new_with_label(
        "Çökme testi: child SIGSEGV ile çöksün (sonlanma takibini göstermek için)");

    gtk_grid_attach(GTK_GRID(grid), lbl_op,         0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), app.combo,      1, 0, 3, 1);
    gtk_grid_attach(GTK_GRID(grid), lbl_a,          0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), app.entry_a,    1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), app.label_b,    2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), app.entry_b,    3, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(grid), app.crash_check,1, 2, 3, 1);

    g_signal_connect(app.combo,   "changed",  G_CALLBACK(on_op_changed), NULL);
    g_signal_connect(app.entry_a, "activate", G_CALLBACK(on_calculate),  NULL);
    g_signal_connect(app.entry_b, "activate", G_CALLBACK(on_calculate),  NULL);

    /* Butonlar */
    GtkWidget *buttons = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(buttons),
        make_button("Hesapla", "suggested-action", G_CALLBACK(on_calculate)),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons),
        make_button("Tüm işlemleri paralel çalıştır", NULL, G_CALLBACK(on_run_all)),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(buttons),
        make_button("Seçili child'ı durdur (SIGTERM)", "destructive-action",
                    G_CALLBACK(on_kill_selected)),
        FALSE, FALSE, 0);
    gtk_box_pack_end(GTK_BOX(buttons),
        make_button("Bitenleri temizle", NULL, G_CALLBACK(on_clear)),
        FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(root), buttons, FALSE, FALSE, 0);

    app.error_label = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(app.error_label), 0.0f);
    gtk_style_context_add_class(gtk_widget_get_style_context(app.error_label), "error");
    gtk_box_pack_start(GTK_BOX(root), app.error_label, FALSE, FALSE, 0);

    /* Sonuc tablosu */
    app.store = gtk_list_store_new(N_COLS,
                                   G_TYPE_INT,      /* COL_ID     */
                                   G_TYPE_INT,      /* COL_PID    */
                                   G_TYPE_STRING,   /* COL_OP     */
                                   G_TYPE_STRING,   /* COL_INPUT  */
                                   G_TYPE_STRING,   /* COL_RESULT */
                                   G_TYPE_STRING,   /* COL_TIME   */
                                   G_TYPE_STRING,   /* COL_STATUS */
                                   G_TYPE_STRING);  /* COL_COLOR  */
    app.tree = gtk_tree_view_new_with_model(GTK_TREE_MODEL(app.store));
    g_object_unref(app.store);  /* artik tree sahibi */

    add_column("#",               COL_ID,     FALSE, FALSE);
    add_column("PID",             COL_PID,    FALSE, FALSE);
    add_column("İşlem",           COL_OP,     FALSE, FALSE);
    add_column("Girdi",           COL_INPUT,  FALSE, FALSE);
    add_column("Sonuç",           COL_RESULT, FALSE, TRUE);
    add_column("Süre (ms)",       COL_TIME,   FALSE, FALSE);
    add_column("Sonlanma durumu", COL_STATUS, TRUE,  FALSE);

    GtkWidget *scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scroll),
                                   GTK_POLICY_AUTOMATIC, GTK_POLICY_AUTOMATIC);
    gtk_scrolled_window_set_shadow_type(GTK_SCROLLED_WINDOW(scroll), GTK_SHADOW_IN);
    gtk_container_add(GTK_CONTAINER(scroll), app.tree);
    gtk_box_pack_start(GTK_BOX(root), scroll, TRUE, TRUE, 0);

    app.summary_label = gtk_label_new("");
    gtk_label_set_xalign(GTK_LABEL(app.summary_label), 0.0f);
    gtk_box_pack_start(GTK_BOX(root), app.summary_label, FALSE, FALSE, 0);

    /* Parent olay gunlugu */
    GtkWidget *frame = gtk_frame_new("Parent olay günlüğü");
    app.log_view = gtk_text_view_new();
    gtk_text_view_set_editable(GTK_TEXT_VIEW(app.log_view), FALSE);
    gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(app.log_view), FALSE);
    gtk_text_view_set_monospace(GTK_TEXT_VIEW(app.log_view), TRUE);
    gtk_text_view_set_left_margin(GTK_TEXT_VIEW(app.log_view), 6);
    GtkWidget *log_scroll = gtk_scrolled_window_new(NULL, NULL);
    gtk_widget_set_size_request(log_scroll, -1, 160);
    gtk_container_add(GTK_CONTAINER(log_scroll), app.log_view);
    gtk_container_add(GTK_CONTAINER(frame), log_scroll);
    gtk_box_pack_start(GTK_BOX(root), frame, FALSE, FALSE, 0);

    gtk_combo_box_set_active(GTK_COMBO_BOX(app.combo), OP_ADD);
    update_summary();
    gtk_widget_show_all(app.window);
}

int main(int argc, char *argv[])
{
    gtk_init(&argc, &argv);
    app.jobs = g_ptr_array_new();
    build_ui();
    log_msg("[Parent] PID %d hazır. Bir işlem seçip Hesapla'ya basın.", (int)getpid());
    gtk_main();
    return 0;
}
