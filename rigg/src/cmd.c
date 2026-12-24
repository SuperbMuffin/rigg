#define _POSIX_C_SOURCE 200809L

#include "cmd.h"
#include "toml.h"

#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef RIGG_CORE_PATH
#define RIGG_CORE_PATH "/usr/local/share/rigg/core"
#endif

#define C_GREEN "\033[1;32m"
#define C_RESET "\033[0m"
#define STATUS_WIDTH 12

static int use_color(void)
{
  static int cached = -1;
  if (cached >= 0)
    return cached;

  const char *force = getenv("FORCE_COLOR");
  if (force && force[0] != '\0' && strcmp(force, "0") != 0)
  {
    cached = 1;
    return cached;
  }

  const char *no_color = getenv("NO_COLOR");
  if (no_color && no_color[0] != '\0')
  {
    cached = 0;
    return cached;
  }

  cached = isatty(fileno(stderr));
  return cached;
}

static void status(const char *verb, const char *fmt, ...)
{
  char label[STATUS_WIDTH + 1];
  snprintf(label, sizeof(label), "[%s]", verb);

  if (use_color())
    fprintf(stderr, C_GREEN "%-*s" C_RESET " ", STATUS_WIDTH, label);
  else
    fprintf(stderr, "%-*s ", STATUS_WIDTH, label);

  va_list ap;
  va_start(ap, fmt);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
  fputc('\n', stderr);
}

static int mkdir_p(const char *path)
{
  char tmp[4096];
  snprintf(tmp, sizeof(tmp), "%s", path);
  for (char *p = tmp + 1; *p; p++)
  {
    if (*p == '/')
    {
      *p = '\0';
      if (mkdir(tmp, 0755) < 0 && errno != EEXIST)
      {
        fprintf(stderr, "rigg: cannot create directory '%s': %s\n", tmp, strerror(errno));
        return -1;
      }
      *p = '/';
    }
  }
  if (mkdir(tmp, 0755) < 0 && errno != EEXIST)
  {
    fprintf(stderr, "rigg: cannot create directory '%s': %s\n", tmp, strerror(errno));
    return -1;
  }
  return 0;
}

static int write_file(const char *path, const char *content)
{
  FILE *f = fopen(path, "wx");
  if (!f)
  {
    fprintf(stderr, "rigg: '%s' already exists\n", path);
    return -1;
  }
  fputs(content, f);
  fclose(f);
  return 0;
}

static int is_dir(const char *path)
{
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static int is_file(const char *path)
{
  struct stat st;
  return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static const char *core_root(void)
{
  const char *path = getenv("RIGG_CORE_PATH");
  if (path && path[0])
    return path;
  return RIGG_CORE_PATH;
}

static int ensure_project(const char *dir)
{
  char toml_path[4096];
  snprintf(toml_path, sizeof(toml_path), "%s/project.toml", dir);
  if (!is_file(toml_path))
  {
    fprintf(stderr, "rigg: no project.toml found\n");
    return -1;
  }
  return 0;
}

static int run_riggc(const char *dir, int check_only, const ProjectToml *toml, BuildFlags flags)
{
  char cmd[4096];
  int pos = snprintf(cmd, sizeof(cmd), "riggc");
  if (check_only)
    pos += snprintf(cmd + pos, sizeof(cmd) - (size_t) pos, " --check");
  if (flags.emit_ir)
    pos += snprintf(cmd + pos, sizeof(cmd) - (size_t) pos, " --emit-ir");
  if (flags.unsafe)
    pos += snprintf(cmd + pos, sizeof(cmd) - (size_t) pos, " --unsafe");
  if (toml->opt[0])
    pos += snprintf(cmd + pos, sizeof(cmd) - (size_t) pos, " %s", toml->opt);
  snprintf(cmd + pos, sizeof(cmd) - (size_t) pos, " %s", dir);

  int rc = system(cmd);
  if (rc != 0)
  {
    fprintf(stderr, "rigg: build failed\n");
    return -1;
  }
  return 0;
}

/* Scaffold the project files into an existing directory */
static int scaffold(const char *dir, const char *name)
{
  char path[4096];

  snprintf(path, sizeof(path), "%s/project.toml", dir);
  char toml[512];
  snprintf(toml, sizeof(toml),
           "name = \"%s\"\n"
           "version = \"0.1.0\"\n"
           "author = \"\"\n"
           "opt = 0\n",
           name);
  if (write_file(path, toml) < 0)
    return -1;

  snprintf(path, sizeof(path), "%s/project.meta", dir);
  if (write_file(path, "main\n") < 0)
    return -1;

  snprintf(path, sizeof(path), "%s/main.fn", dir);
  if (write_file(path, "fn main()\n{\n}\n") < 0)
    return -1;

  return 0;
}

int cmd_init(const char *dir)
{
  /* Derive a name from the directory */
  const char *name = strrchr(dir, '/');
  name = name ? name + 1 : dir;
  if (strcmp(name, ".") == 0)
  {
    /* Use cwd name */
    static char cwd[4096];
    if (getcwd(cwd, sizeof(cwd)))
    {
      const char *p = strrchr(cwd, '/');
      name = p ? p + 1 : cwd;
    }
    else
      name = "project";
  }

  if (scaffold(dir, name) < 0)
    return 1;

  status("Created", "project '%s'", name);
  return 0;
}

int cmd_new(const char *name)
{
  char dir[4096];
  snprintf(dir, sizeof(dir), "%s/src", name);

  if (is_dir(name))
  {
    fprintf(stderr, "rigg: directory '%s' already exists\n", name);
    return 1;
  }

  if (mkdir_p(dir) < 0)
    return 1;

  /* README */
  char readme_path[4096];
  snprintf(readme_path, sizeof(readme_path), "%s/README.md", name);
  char readme[512];
  snprintf(readme, sizeof(readme), "# %s\n", name);
  if (write_file(readme_path, readme) < 0)
    return 1;

  if (scaffold(dir, name) < 0)
    return 1;

  status("Created", "project '%s'", name);
  return 0;
}

int cmd_add(const char *dir, int argc, char **argv)
{
  if (ensure_project(dir) < 0)
    return 1;

  if (argc < 3)
  {
    fprintf(stderr, "rigg: 'add' requires at least one library name\n");
    return 1;
  }

  const char *root = core_root();
  char src[4096];
  char dst[4096];
  struct stat st;

  if (!is_dir(root))
  {
    fprintf(stderr, "rigg: core library directory '%s' not found\n", root);
    return 1;
  }

  for (int i = 2; i < argc; i++)
  {
    const char *name = argv[i];

    snprintf(src, sizeof(src), "%s/%s", root, name);
    if (!is_dir(src))
    {
      fprintf(stderr, "rigg: core library '%s' not found in '%s'\n", name, root);
      return 1;
    }

    snprintf(dst, sizeof(dst), "%s/%s", dir, name);
    if (lstat(dst, &st) == 0)
    {
      fprintf(stderr, "rigg: '%s' already exists\n", dst);
      return 1;
    }
  }

  for (int i = 2; i < argc; i++)
  {
    const char *name = argv[i];

    snprintf(src, sizeof(src), "%s/%s", root, name);
    snprintf(dst, sizeof(dst), "%s/%s", dir, name);

    if (symlink(src, dst) < 0)
    {
      fprintf(stderr, "rigg: cannot link '%s' to '%s': %s\n", dst, src, strerror(errno));
      return 1;
    }
  }

  status("Added", "%d core library link%s", argc - 2, argc - 2 == 1 ? "" : "s");
  return 0;
}

int cmd_build(const char *dir, BuildFlags flags)
{
  if (ensure_project(dir) < 0)
    return 1;

  ProjectToml toml;
  if (toml_load(dir, &toml) < 0)
    return 1;

  if (run_riggc(dir, 0, &toml, flags) < 0)
    return 1;

  /* Rename build/out to build/<name> */
  char out_path[4096];
  char named_path[4096];
  snprintf(out_path, sizeof(out_path), "%s/build/out", dir);
  snprintf(named_path, sizeof(named_path), "%s/build/%s", dir, toml.name);

  if (is_file(out_path))
  {
    if (rename(out_path, named_path) < 0)
    {
      fprintf(stderr, "rigg: cannot rename output: %s\n", strerror(errno));
      return 1;
    }
  }

  if (toml.version[0])
    status("Built", "%s v%s → build/%s", toml.name, toml.version, toml.name);
  else
    status("Built", "%s → build/%s", toml.name, toml.name);
  return 0;
}

int cmd_run(const char *dir, BuildFlags flags)
{
  if (ensure_project(dir) < 0)
    return 1;

  ProjectToml toml;
  if (toml_load(dir, &toml) < 0)
    return 1;

  if (cmd_build(dir, flags) != 0)
    return 1;

  char bin[4096];
  snprintf(bin, sizeof(bin), "%s/build/%s", dir, toml.name);

  if (!is_file(bin))
  {
    fprintf(stderr, "rigg: binary '%s' not found after build\n", bin);
    return 1;
  }

  char cmd[4096];
  snprintf(cmd, sizeof(cmd), "%s", bin);
  return system(cmd) != 0 ? 1 : 0;
}

int cmd_check(const char *dir)
{
  if (ensure_project(dir) < 0)
    return 1;

  ProjectToml toml;
  if (toml_load(dir, &toml) < 0)
    return 1;

  BuildFlags no_flags = {0};
  return run_riggc(dir, 1, &toml, no_flags) < 0 ? 1 : 0;
}
