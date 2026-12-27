#!/usr/bin/env python3
#
# Sets the modification time of every bundled example (*.fract) to the date on which it was added
# to the git repository (see issue #927). Git doesn't store file dates, so without this all examples
# of a package have the date of the build, and the file dialog can't sort them by age.
#
# The build workflows run it before the program is packaged. A renamed or moved example keeps the
# date of the original file. The content of the files is never changed.
#
# It needs the whole history. In a shallow clone it changes nothing and prints a warning, so a
# build never fails because of the dates.
#
# Requires Python 3.6 or newer and git.
#
# usage: mandelbulber2/tools/set_example_dates.py [--dry-run]

import argparse
import os
import subprocess
import sys
import time

REPOSITORY = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
EXAMPLES = 'mandelbulber2/deploy/share/mandelbulber2/examples'


def git(*arguments):
	return subprocess.run(['git', '-c', 'core.quotepath=off', '-C', REPOSITORY] + list(arguments),
		stdout=subprocess.PIPE, check=True).stdout.decode('utf-8', 'replace')


def dates_of_files(files):
	"""date of the commit which added a file, followed through exact renames"""
	name_now = {name: name for name in files}
	dates = {}
	# newest commits first; -M100% compares only the ids of the files, so it also works fast in a
	# clone without the old file contents
	log = git('log', '--format=@%at', '--name-status', '-M100%', '--diff-filter=AR')
	timestamp = 0
	for line in log.splitlines():
		if line.startswith('@'):
			timestamp = int(line[1:])
			continue
		fields = line.split('\t')
		# the name is done where the file was added: an older commit with the same name added another
		# file, which was deleted since then
		if len(fields) == 2 and fields[1] in name_now:
			dates[name_now.pop(fields[1])] = timestamp
		elif len(fields) == 3 and fields[2] in name_now:
			name = name_now.pop(fields[2])
			dates[name] = timestamp
			name_now[fields[1]] = name
	return dates


def main():
	parser = argparse.ArgumentParser(description='Sets the dates of the examples from the git history')
	parser.add_argument('--dry-run', action='store_true', help='only print the dates')
	arguments = parser.parse_args()

	try:
		if git('rev-parse', '--is-shallow-repository').strip() == 'true':
			print('WARNING: shallow clone, the dates of the examples are not set')
			return 0
		files = [name for name in git('ls-files', EXAMPLES).splitlines() if name.endswith('.fract')]
		dates = dates_of_files(files)
	except (OSError, subprocess.CalledProcessError) as error:
		print('WARNING: no git history, the dates of the examples are not set:', error)
		return 0

	count = 0
	failed = 0
	for name in files:
		path = os.path.join(REPOSITORY, name)
		if name not in dates or not os.path.isfile(path):
			continue
		if arguments.dry_run:
			print(time.strftime('%Y-%m-%d', time.localtime(dates[name])), name[len(EXAMPLES) + 1:])
		else:
			try:
				os.utime(path, (dates[name], dates[name]))
			except OSError as error:
				print('WARNING: date not set:', error)
				failed += 1
				continue
		count += 1
	print('%d of %d examples have a date' % (count, len(files)))
	if failed:
		print('WARNING: the dates of %d examples could not be set' % failed)
	return 0


if __name__ == '__main__':
	sys.exit(main())
