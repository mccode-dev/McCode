#!/usr/bin/env python3
# -*- coding: utf-8 -*-
import logging
import argparse
import json
import math
import sys
import os
from os.path import join, dirname
from os import walk
import shutil
import glob
import concurrent.futures
import jinja2

ERROR_PERCENT_THRESSHOLD_ACCEPT = 20

# Skip diff/coplot for data dirs holding a file larger than this: an 18 Mpixel
# PSD (~100 MB .dat) needs ~5 GB RAM per mcplotdiff-html job, and N parallel
# jobs OOM-kill a 16 GB CI runner (the resulting html is unviewable anyway).
DIFF_MAX_FILESIZE = 50 * 1024 * 1024

def has_output(d):
    ''' simulation output the plot loader reads: McCode format, NeXus, or a scan's mccode.dat '''
    return any(os.path.isfile(os.path.join(d, f)) for f in ("mccode.sim", "mccode.h5", "mccode.dat"))

def has_huge_file(*dirs):
    return any(e.is_file() and e.stat().st_size > DIFF_MAX_FILESIZE
               for d in dirs for e in os.scandir(d))

sys.path.append(os.path.join(os.path.dirname(__file__), '..'))
from mccodelib import utils, mccode_config

def percent_of(testval, targetval):
    ''' testval in percent of targetval, a 0 target counts as 100% only for a 0 testval '''
    if targetval == 0:
        return 100 if testval == 0 else 0
    return 100.0 * testval / targetval

NSIGMA_MIN_EVENTS = 100   # as in mctest: error bars from fewer effective events are not used

def accepted(testval, testerr, targetval, targeterr=None, nsigma=None, statfactor=None):
    ''' same rule as mctest: within 20% or, if the test ran with --nsigma, within nsigma x the
    combined error bar (a target without _ERR is assumed to come from the unscaled ncount,
    i.e. sqrt(1 + statfactor) x the test run's error bar);
    a target given with its _ERR is judged by the error bars alone. Error bars from fewer
    than NSIGMA_MIN_EVENTS effective events (I/ERR)^2 are not used, the 20% rule applies. '''
    within20 = abs(round(percent_of(testval, targetval)) - 100) <= ERROR_PERCENT_THRESSHOLD_ACCEPT
    def ok(v, e):
        return v != 0 and bool(e) and (v / e) ** 2 >= NSIGMA_MIN_EVENTS
    if nsigma is None or not ok(testval, testerr) or (targeterr is not None and not ok(targetval, targeterr)):
        return within20
    err = math.hypot(testerr, targeterr) if targeterr is not None else math.sqrt(1 + (statfactor or 1)) * testerr
    insigma = abs(testval - targetval) <= nsigma * err
    return insigma if targeterr is not None else (within20 or insigma)

def scantree(path):
    """Yield DirEntry objects for complete test label dirs, i.e. holding testresults_<label>.json."""
    for entry in os.scandir(path):
        if entry.is_dir() and os.path.isfile(join(entry.path, "testresults_%s.json" % entry.name)):
            yield entry

def get_oldest_dir(directory_name):
    files = [(e.stat().st_mtime, e.path) for e in scantree(directory_name)]
    return min(files)[1] if files else None

def get_default_diffworkers():
    ''' Number of mcplotdiff-html comparisons to run in parallel by default:
        the number of processors available to this process. Prefers
        os.sched_getaffinity(0) (Linux only) over os.cpu_count(), since the
        former respects cgroup/taskset CPU restrictions (e.g. inside a
        container or batch job allocation) that the latter ignores. '''
    try:
        return len(os.sched_getaffinity(0))
    except AttributeError:
        # os.sched_getaffinity doesn't exist on macOS/Windows
        return os.cpu_count() or 4

def run_normal_mode(testdir, reflabel, nodiff=False, diffmax=300, diffall=True, diffworkers=None):
    ''' load test data and print to html label '''

    if diffworkers is None:
        diffworkers = get_default_diffworkers()

    # jobs collected during row-building, run in parallel afterwards (see
    # plan_diff_link()/plan_coplot_link() below for why this is a
    # two-phase process)
    pending_diff_jobs = []

    # e.g. MCPLOT="mcplot-pyqtgraph" (whatever backend the user has
    # configured as their default plotter) -> mcplot_prefix="mcplot",
    # regardless of which backend that happens to be - the diff/coplot
    # comparison cells always use the html backend specifically, since
    # that's what's viewable directly from the generated report without
    # needing a local GUI session.
    mcplot_prefix = mccode_config.configuration["MCPLOT"].split('-')[0]  # "mcplot" or "mxplot"
    diffplotter = mcplot_prefix + "diff-html"                            # "mcplotdiff-html"
    coplotter = mcplot_prefix.replace('plot', '') + "coplot-html"        # "mccoplot-html"

    def get_col_header(label, meta, ref=""):
        meta = meta or {}
        summary = ""
        sfile = join(testdir, label, "summary.txt")
        if os.path.exists(sfile):
            last = (open(sfile).read().strip().splitlines() or [""])[-1]   # verdict line
            if last == "SUCCESS" or ": SUCCESS (" in last:                  # default / --config mode
                color, status = "green", "SUCCESS"
            elif "permissive mode" in last:
                color, status = "orange", "PERMISSIVE"
            else:
                color, status = "red", "FAILED"
            summary = '<br><a href="%s/summary.txt" style="color:%s"><b>%s</b></a>' % (label, color, status)
        try:
            return "<br>".join((label + ref + " - " + meta.get("ncount", ""), meta.get("hostname", ""), "CPU: " + meta.get("cpu_type", ""), "GPU: " + meta.get("gpu_type", ""), meta.get("date", ""), "Runtime: " + meta.get("walltime", "n/a"), "Compilation: " + meta.get("compiletime", "n/a"), "Simulation: " + meta.get("simtime", "n/a"))) + summary
        except:
            return "<br>UNDEFINED"

    def get_header_lst(meta):
        ''' composes an easily-templatable list fom a "_meta" test header object '''
        lst = []
        if meta is not None:
            lst.append(meta["ncount"])
            lst.append(meta["date"])
            lst.append(meta["hostname"])
            lst.append(meta["user"])
            lst.append(meta["cpu_type"])
            lst.append(meta["gpu_type"])
            lst.append(meta["date"])
        return lst

    def get_data_url(cellobj):
        ''' Reconstructs the relative "label/instrname/testnb/" data directory
            for a cellobj, the same way get_cell_tuple() does for its own
            cell - used here to also locate the *reference* column's data
            directory when generating a diff link. '''
        label = cellobj["localfile"].split("/")
        if len(label) == 1:
            label = cellobj["localfile"].split("\\")
        label = label[len(label) - 3]
        return label + "/" + cellobj["instrname"] + "/" + str(cellobj["testnb"]) + "/"

    def plan_diff_link(refcellobj, url, label, row, col_idx):
        ''' Decides whether a diff against the reference column is
            applicable, and if so either:
              - returns the link immediately, if a cached diff already
                exists on disk, or
              - registers a pending job to be run later (see the parallel
                execution pass after all rows have been built, below), and
                optimistically returns the link the job is expected to
                produce. If the job later fails, the corresponding cell in
                `row` is patched to drop the link (see the execution pass).

            This is deliberately NOT where the mcplotdiff-html subprocess is
            actually run: with ~300+ rows x multiple columns, running these
            one at a time while building the table serializes what is an
            embarrassingly parallel, purely I/O+CPU bound batch of
            independent jobs (disjoint output directories, no shared
            state). Collecting them here and running them via a bounded
            thread pool afterwards is a straightforward, safe win. '''
        if nodiff:
            return None
        if refcellobj is None or refcellobj.get("testval") is None:
            # no valid reference data to diff against
            return None

        ref_url = get_data_url(refcellobj)
        test_abs = join(testdir, url)
        ref_abs = join(testdir, ref_url)
        if not (has_output(test_abs) and has_output(ref_abs)):
            # nothing mcplotdiff-html can compare
            return None
        if has_huge_file(test_abs, ref_abs):
            logging.info("Skipping mcplotdiff-html for %s: data file > %d MB" % (url, DIFF_MAX_FILESIZE // 2**20))
            return None

        outdir_rel = join(url, "diff_vs_%s" % reflabel)
        outdir_abs = join(testdir, outdir_rel)
        index_abs = join(outdir_abs, "index.html")
        link = (outdir_rel + "/index.html").replace(os.sep, '/').replace('//', '/')

        if os.path.isfile(index_abs):
            # already cached from a previous run, nothing to do
            return link

        cmd = '%s "%s" "%s" --nobrowse -A "%s" -B "%s" --output "%s"' % (
            diffplotter, test_abs, ref_abs, label, reflabel, outdir_abs)

        pending_diff_jobs.append({
            'cmd': cmd,
            'index_abs': index_abs,
            'row': row,
            'col_idx': col_idx,
            'url_index': 8,  # position of diffurl in the cell tuple returned by get_cell_tuple()
        })
        return link

    def plan_coplot_link(refcellobj, url, label, row, col_idx):
        ''' Same idea as plan_diff_link(), but for an mcplot-coplot-html
            overlay (a/b plotted on the same axes) rather than a
            difference plot. Independent of, but run through the same
            pending-jobs pool as, the diff link above - both compare the
            same cell against the same reference column, they just show
            the comparison two different ways. '''
        if nodiff:
            return None
        if refcellobj is None or refcellobj.get("testval") is None:
            # no valid reference data to co-plot against
            return None

        ref_url = get_data_url(refcellobj)
        test_abs = join(testdir, url)
        ref_abs = join(testdir, ref_url)
        if not (has_output(test_abs) and has_output(ref_abs)):
            # nothing mcplot-coplot-html can compare
            return None
        if has_huge_file(test_abs, ref_abs):
            logging.info("Skipping mcplot-coplot-html for %s: data file > %d MB" % (url, DIFF_MAX_FILESIZE // 2**20))
            return None

        outdir_rel = join(url, "coplot_vs_%s" % reflabel)
        outdir_abs = join(testdir, outdir_rel)
        index_abs = join(outdir_abs, "index.html")
        link = (outdir_rel + "/index.html").replace(os.sep, '/').replace('//', '/')

        if os.path.isfile(index_abs):
            # already cached from a previous run, nothing to do
            return link

        cmd = '%s "%s" "%s" --nobrowse --output "%s"' % (
            coplotter, test_abs, ref_abs, outdir_abs)

        pending_diff_jobs.append({
            'cmd': cmd,
            'index_abs': index_abs,
            'row': row,
            'col_idx': col_idx,
            'url_index': 9,  # position of coplotUrl in the cell tuple returned by get_cell_tuple()
        })
        return link

    def get_cell_tuple(cellobj, refval=None, refcellobj=None, row=None, col_idx=None):
        ''' set up and format cell data '''
        state = None
        compiletime = None
        runtime = None
        testval = None
        refp = None
        # Decostruct localfile path to find 'label' corresponding to current cell
        label = cellobj["localfile"].split("/");
        # If localfile was not split by "/", the input was likely generated on Windows:
        if len(label)==1:
            label = cellobj["localfile"].split("\\");

        label=label[len(label)-3];
        # URL for test output data in success (i.e. 1/ or 2/ etc.)
        url =  label + "/" + cellobj["instrname"] +  "/" + str(cellobj["testnb"]) + "/"
        # URL for compiling instrs - without data
        burl = label + "/" + cellobj["instrname"] +  "/"
        # URL for instruments that failed compiling
        curl = label + "/" + cellobj["instrname"] +  "/compile_stdout.txt"
        # Display URL if display succeeded
        durl = label + "/" + cellobj["instrname"] +  "/display/index.html"
        # Display URL if display failed
        fdurl = label + "/" + cellobj["instrname"] +  "/displaylog.txt"

        if cellobj["testnb"] <= 1:
            if not cellobj["displayed"]:
                val=-1
                if cellobj["displaytime"] is not None:
                    val=cellobj["displaytime"]
                display="<strong><font color=\"#FFA500\">DISPLAY(%d s): FAILED! (log)</font></strong>"  % val
                displayurl=fdurl
            else:
                display="<strong>DISPLAY(%d s): OK (link)<strong>" % cellobj["displaytime"]
                displayurl=durl
        else:
            display=""
            displayurl=""
        
        if cellobj.get("errmsg"):
            color = "red" if cellobj.get("failed") else "green"
            return (4, "<strong><font color=\"%s\">%s</font></strong>" % (color, cellobj["errmsg"]), "", "", "", curl, "", "")
        if not cellobj["compiled"]:
            if cellobj["linted"]:
                state = 4
                return (state, "<strong><font color=\"#8B4000\">C-linter output</font></strong>", "", "", "", curl, "", "")
            else:
                state = 4
                return (state, "<strong><font color=\"red\">! Compile error !</font></strong>", "", "", "", curl, "", "")
        elif not cellobj["didrun"]:
            state = 3
            compiletime = "%.2f s" % cellobj["compiletime"]
            if cellobj["testnb"] > 1:
                # if this is a second test of the same instr, it was already compiled, thus 0.001 compiletime is nonsense
                compiletime = ""
            runtime = "TIMEOUT after %d s" % cellobj["runtime"] if cellobj.get("timedout") else ""
            return (state, compiletime, runtime, "", "", burl, display, displayurl)
        elif cellobj["testval"]==None:
            testval = "missing"
            runtime = "%.2f s" % cellobj["runtime"]
            compiletime = "%.2f s" % cellobj["compiletime"]
            if cellobj["testnb"] > 1:
                compiletime = ""
            state = 2
            return (state, compiletime, runtime, testval, "", url, display, displayurl)
        elif cellobj.get("scan"):
            # one cell pr. %Scan, per-point details in the hover tooltip
            runtime = "%.2f s" % cellobj["runtime"]
            compiletime = "%.2f s" % cellobj["compiletime"] if cellobj["testnb"] <= 1 else ""
            testvals = cellobj["testval"]
            refvals = cellobj["targetval"]
            percents = [percent_of(t, r) for t, r in zip(testvals, refvals)]
            testerrs = cellobj.get("testerr") or [0] * len(testvals)
            targeterrs = cellobj.get("targeterr") or [None] * len(refvals)
            numok = len([1 for t, e, r, re_ in zip(testvals, testerrs, refvals, targeterrs) if accepted(t, e, r, re_, cellobj.get("nsigma"), cellobj.get("statfactor"))])
            state = 1 if numok == len(percents) == len(refvals) else 2
            testval = "scan, %d/%d pts" % (len(testvals), len(refvals))
            refp = "%d/%d pts OK" % (numok, len(refvals))
            tooltip = "\n".join("%d: %.4g / %.4g = %.0f%%" % (i, t, r, p) for i, (t, r, p) in enumerate(zip(testvals, refvals, percents)))
            diffurl = None
            coplotUrl = None
            if diffall or state == 2:
                diffurl = plan_diff_link(refcellobj, url, label, row, col_idx)
                coplotUrl = plan_coplot_link(refcellobj, url, label, row, col_idx)
            return (state, compiletime, runtime, testval, refp, url, display, displayurl, diffurl, coplotUrl, tooltip)
        else:
            testval = "%.2g" % float(cellobj["testval"])
            runtime = "%.2f s" % cellobj["runtime"]
            compiletime = "%.2f s" % cellobj["compiletime"]
            if cellobj["testnb"] > 1:
                compiletime = ""

            # Always use embedded target value
            refval = float(cellobj["targetval"])
            testval = float(cellobj["testval"])
            refp = abs(percent_of(testval, refval))
            if not accepted(testval, cellobj.get("testerr") or 0, refval, cellobj.get("targeterr"), cellobj.get("nsigma"), cellobj.get("statfactor")):
                state = 2
            else:
                state = 1
            if abs(refp)>1000:
                refp = "%2.g" % refp + "%"
            else:
                refp = "%2.f" % refp + "%"

            diffurl = None
            coplotUrl = None
            if diffall or state == 2:
                diffurl = plan_diff_link(refcellobj, url, label, row, col_idx)
                coplotUrl = plan_coplot_link(refcellobj, url, label, row, col_idx)

            return (state, compiletime, runtime, testval, refp, url, display, displayurl, diffurl, coplotUrl)

    def get_empty_cell_tuple(tag=None):
        ''' return a "state_four" black cell, optionally with a tag, this could be "no ref" or "no test" etc. '''
        if tag is not None:
            return (4, tag)
        return (4, )

    def has_test(labels):
        ''' labels : [(t, obj, meta)] '''
        for l in labels:
            if len(l.keys()) > 0:
                return True
        return False

    def iterate_obj_to_populate_rows(iterobj, otherobjs, rows, ncols, use_iterobj_refvalue=True, del_used_from_overobjs=True):
        '''
        Used to construct rows from a dict and a list of dicts with similar keys, either
        from a reference column, or as egalitarian with a lead "iterate" object. Appends to rows.
        
        cols: if higher than 1+len(otherobjs), empty cells are first appended to rows, in order to orient cols correctly)
        '''
        # use default order, default sorting (e.g. list.sort()) wasn't satisfactory
        for key in list(iterobj.keys()): 
            row = []
            rows.append(row)
            # instr, with the lead column's output type
            d = join(testdir, get_data_url(iterobj[key]))
            fmt = " (NeXus)" if os.path.isfile(join(d, "mccode.h5")) else " (McCode)" if has_output(d) else ""
            row.append(key + fmt)

            # prepare row list to have the requested amount of cells (cols)
            for i in range(ncols - len(otherobjs) - 1):
                tag = "no test"
                if i == 0:
                    tag = "not on branch"
                row.append(get_empty_cell_tuple(tag))

            # ref col
            row.append(get_cell_tuple(iterobj[key]))

            # remaining cols
            for obj in otherobjs:
                o = obj.get(key, None)
                if o:
                    # use reference/iterobj targetval, or native/None
                    targetval = o.get("targetval", None)
                    if use_iterobj_refvalue:
                        targetval = iterobj[key]["targetval"]
                    # diff cells always compare against the true reference
                    # column (refobj), regardless of which object is
                    # currently driving iteration (iterobj may be a
                    # fallback "lead" column rather than refobj itself, in
                    # the untested multi-column case below)
                    refcellobj = refobj.get(key, None)
                    col_idx = len(row)
                    row.append(get_cell_tuple(o, targetval, refcellobj=refcellobj, row=row, col_idx=col_idx))

                    # delete "used" cell keys
                    if del_used_from_overobjs:
                        del obj[key]
                else:
                    errmsg = iterobj[key]["errmsg"]
                    row.append(get_empty_cell_tuple("not on branch"))

    # load test data
    alllabels = sorted(e.name for e in scantree(testdir))
    # get number of data columns
    numcols= len(alllabels)

    refobj = None
    refmeta = None
    testlabels = []
    testobjs = []
    testmetas =  []
    for t in alllabels:
        obj = json.loads(open(join(testdir, t, "testresults_%s.json" % t)).read())
        meta = obj.get("_meta", None)
        if meta:
            del obj["_meta"]
        if reflabel == t:
            refobj = obj
            refmeta = meta
        else:
            testlabels.append(t)
            testobjs.append(obj)
            testmetas.append(meta)

    # create header row
    hrow = []
    hrow.append(get_col_header(reflabel, refmeta, " (ref)"))
    for i in range(len(testlabels)):
        hrow.append(get_col_header(testlabels[i], testmetas[i]))

    # create rows - 1) all instr tests in reference
    rows = []
    iterate_obj_to_populate_rows(refobj, testobjs, rows, ncols=numcols)

    # WARNING: untested in the non-trivial case
    while has_test(testobjs):
        leadcol = testobjs.pop(0)
        iterate_obj_to_populate_rows(leadcol, testobjs, rows, ncols=numcols, use_iterobj_refvalue=False)

    # Run all collected mcplotdiff-html/mcplot-coplot-html jobs in parallel
    # now that every row has been built (see plan_diff_link()/
    # plan_coplot_link() above). Each job's cell already holds the
    # *expected* link optimistically; if the job fails or times out, patch
    # that specific cell back to drop the link rather than leaving a dead
    # one in the rendered report.
    if pending_diff_jobs:
        logging.info("Running %d mcplotdiff-html/mcplot-coplot-html comparison(s) (up to %d in parallel)..."
                      % (len(pending_diff_jobs), diffworkers))

        def _run_diff_job(job):
            try:
                utils.run_subtool_noread(job['cmd'], cwd=testdir, timeout=diffmax)
            except Exception as e:
                logging.info("diff/coplot job failed: %s" % str(e))
            return job

        done = 0
        with concurrent.futures.ThreadPoolExecutor(max_workers=diffworkers) as executor:
            futures = [executor.submit(_run_diff_job, job) for job in pending_diff_jobs]
            for future in concurrent.futures.as_completed(futures):
                job = future.result()
                if not os.path.isfile(job['index_abs']):
                    # job failed/timed out: drop the optimistically-set
                    # link, but *only* at this job's own url_index (8 for
                    # a diff job, 9 for a coplot job) - a diff job and a
                    # coplot job for the same cell run independently and
                    # can complete in either order, so blanket-truncating
                    # the tuple here (as opposed to patching just the one
                    # slot) would silently wipe out a successful result
                    # from the other job type sharing this same cell.
                    row = job['row']
                    col_idx = job['col_idx']
                    url_index = job['url_index']
                    cell = list(row[col_idx])
                    while len(cell) <= url_index:
                        cell.append(None)
                    cell[url_index] = None
                    row[col_idx] = tuple(cell)
                done += 1
                if done % 20 == 0 or done == len(pending_diff_jobs):
                    logging.info("  ...%d/%d diffs/coplots done" % (done, len(pending_diff_jobs)))

    text = open(join(dirname(__file__), "main.template")).read()
    # Interactive HTML links only when the runs made them (not with mctest --nohtml)
    plots_html = next(glob.iglob(join(testdir, "*", "*", "*", "02_plots.html")), None) is not None
    html = jinja2.Template(text).render(hrow=hrow, rows=rows, header=get_header_lst(refmeta), html=plots_html)

    # Platform-independent ofile (ensures correct behaviour of mcviewtest and opens browser also on Windows, 
    # irrespective of 'testdir' given as '.' or no inputs)
    ofile = os.path.join(testdir, "%s_output.html" % os.path.basename(os.path.normpath(testdir)))
    print("writing ofile: %s" % ofile)
    open(ofile, "w").write(html)
    return ofile

def run_interactive_mode(testroot):
    ''' a simple utility for deleting useless test directories '''
    for _, dirs, _ in walk(testroot):
        for d in dirs:
            print(d)
            testdir = join(testroot, d)
            for _, tests, _ in walk(join(testroot, d)): break
            for t in tests:
                for _, instrs, _ in walk(join(testroot, d, t)): break
                print("    " + t + " (%d)" % len(instrs))
            ans = input("delete %s (y/n)? " % join(testroot, d))
            if ans == "y":
                try:
                    shutil.rmtree(testdir)
                except Exception as e:
                    print("could not be deleted...", str(e))
        break
    print("maintenance complete")

def main(args):
    if args.verbose:
        logging.basicConfig(level=logging.DEBUG, format="%(message)s")
    else:
        logging.basicConfig(level=logging.INFO, format="%(message)s")

    testroot = args.testroot
    testdir = None
    if args.testdir:
        testdir = args.testdir

    if not args.reflabel:
        print("\nNo reflabel defined, will use oldest subfolder in current workdir")
        print("(cwd=%s)" % os.getcwd())
        reflabel= get_oldest_dir(os.getcwd())
        if reflabel is None:
            print("No subfolders found in current workdir:")
            exit(-1)
        else:
            reflabel=os.path.basename(reflabel)
    else:
        # Remove trailling Unix directory separator if present (tab-completion)
        reflabel = args.reflabel.rstrip('/')

    print("--> Using reflabel=%s\n" % reflabel)

    if not testdir and testroot:
        print("interactive mode")
        run_interactive_mode(testroot)
        exit(-1)
    else:
        if testdir is None:
            print("No testdir defined, will use current dir")
            print("--> Using testdir=%s\n" % os.getcwd())
            testdir=os.getcwd()
        diffmax = 300
        if args.diffmax:
            diffmax = int(args.diffmax[0])
        diffworkers = get_default_diffworkers()
        if args.diffworkers:
            diffworkers = int(args.diffworkers[0])
        diffall = not args.diff_errors_only
        ofile = run_normal_mode(testdir, reflabel, nodiff=args.nodiff, diffmax=diffmax,
                        diffall=diffall, diffworkers=diffworkers)
        # one copy of the js libs for all columns and the diff/coplot pages
        utils.dedupe_shared_js(testdir)

    if not args.nobrowse:
        mccode_config.open_in_browser(ofile)
        quit()


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('testdir', nargs="?", help='test data is drawn from this root folder')
    parser.add_argument('--reflabel', nargs="?", help='Reference label name for comparison between multiple test runs (oldest subfolder in PWD is used if unset)')
    parser.add_argument('--testroot', nargs="?", help='test root folder for test result management')
    parser.add_argument('--verbose', action='store_true', help='output excessive information for debug purposes')
    parser.add_argument('--nobrowse', action='store_true', help='Do not spawn browser on exit')
    parser.add_argument('--nodiff', action='store_true', help='Do not generate the mcplotdiff-html / mccoplot-html comparison pages against the reference column')
    parser.add_argument('--diff-errors-only', dest='diff_errors_only', action='store_true', help='Only generate diff cells for rows that show a discrepancy against the reference (default: diff every row with valid data)')
    parser.add_argument('--diffmax', nargs=1, help='Maximum time (s) allowed per mcplotdiff-html comparison (default 300s)')
    parser.add_argument('--diffworkers', nargs=1, help='Number of mcplotdiff-html comparisons to run in parallel (default: number of available processors)')
    args = parser.parse_args()

    main(args)


