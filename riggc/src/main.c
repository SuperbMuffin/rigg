/*
 * SPDX-License-Identifier: MPL-2.0
 */

#define _POSIX_C_SOURCE 200809L

#include "codegen.h"
#include "diag.h"
#include "project.h"
#include "sema.h"

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int is_opt_flag(const char *arg)
{
  if (strncmp(arg, "-O", 2) == 0 && arg[2] != '\0')
    return 1;
  if (strcmp(arg, "-Ofast") == 0)
    return 1;
  return 0;
}

static double elapsed_secs(const struct timespec *start, const struct timespec *end)
{
  return (double) (end->tv_sec - start->tv_sec) +
         (double) (end->tv_nsec - start->tv_nsec) / 1e9;
}

static const char *project_label(const char *root)
{
  static char cwd[4096];

  if (strcmp(root, ".") == 0)
  {
    if (getcwd(cwd, sizeof(cwd)))
    {
      const char *slash = strrchr(cwd, '/');
      if (slash && slash[1])
        return slash + 1;
      return cwd;
    }
    return "project";
  }

  const char *slash = strrchr(root, '/');
  if (slash && slash[1])
    return slash + 1;
  return root;
}

static const char *opt_profile(const char *opt_level)
{
  if (!opt_level || !opt_level[0] || strcmp(opt_level, "-O0") == 0)
    return "unoptimized";
  return "optimized";
}

int main(int argc, char **argv)
{
  const char *root = ".";
  int emit_ir = 0;
  int check_only = 0;
  int unsafe = 0;
  const char *opt_level = "";

  for (int i = 1; i < argc; i++)
  {
    if (strcmp(argv[i], "--emit-ir") == 0)
      emit_ir = 1;
    else if (strcmp(argv[i], "--check") == 0)
      check_only = 1;
    else if (strcmp(argv[i], "--unsafe") == 0)
      unsafe = 1;
    else if (is_opt_flag(argv[i]))
      opt_level = argv[i];
    else
      root = argv[i];
  }

  struct timespec t0, t1;
  clock_gettime(CLOCK_MONOTONIC, &t0);

  Project proj;
  if (project_load(&proj, root) < 0)
    return 1;

  const char *label = project_label(proj.root);
  diag_status("Checking", "%s (%d concept%s)", label, proj.concept_count,
              proj.concept_count == 1 ? "" : "s");

  SemaResult result;
  sema_check(&proj, &result);

  if (result.count)
  {
    sema_print(&result);
    sema_free(&result);
    project_free(&proj);
    return 1;
  }

  sema_free(&result);

  if (check_only)
  {
    clock_gettime(CLOCK_MONOTONIC, &t1);
    diag_status("Finished", "`check` in %.2fs", elapsed_secs(&t0, &t1));
    project_free(&proj);
    return 0;
  }

  char target_triple[256] = {0};
  FILE *tp = popen("clang -print-target-triple", "r");
  if (tp)
  {
    if (fgets(target_triple, sizeof(target_triple), tp))
    {
      int tlen = (int) strlen(target_triple);
      if (tlen > 0 && target_triple[tlen - 1] == '\n')
        target_triple[tlen - 1] = '\0';
    }
    pclose(tp);
  }

  CodegenOptions opts = {.emit_ir_only = emit_ir,
                         .target_triple = target_triple,
                         .opt_level = opt_level,
                         .unsafe = unsafe};
  int rc = codegen_run(&proj, &opts);

  clock_gettime(CLOCK_MONOTONIC, &t1);
  if (rc == 0)
  {
    const char *mode = emit_ir ? "emit-ir" : "build";
    diag_status("Finished", "`%s` [%s] in %.2fs", mode, opt_profile(opt_level),
                elapsed_secs(&t0, &t1));
  }

  project_free(&proj);
  return rc != 0 ? 1 : 0;
}
