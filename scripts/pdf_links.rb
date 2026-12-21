# SPDX-License-Identifier: MIT
# Read local named destinations from the finished PDF using the locked gem.
require 'pdf/reader'
require 'json'

reader = PDF::Reader.new(ARGV.fetch(0))
objects = reader.objects
root = objects.deref(objects.trailer[:Root])
pages = reader.pages.map { |page| page.attributes }
destinations = {}
walk = lambda do |ref|
  node = objects.deref(ref)
  Array(objects.deref(node[:Kids])).each { |kid| walk.call(kid) }
  Array(objects.deref(node[:Names])).each_slice(2) do |name, item|
    raise "Duplicate PDF destination #{name}" if destinations.key?(name)
    dest = objects.deref(item)
    dest = objects.deref(dest[:D]) if dest.is_a?(Hash)
    raise "Invalid PDF destination #{name}" unless objects.deref(dest.first)[:Type] == :Page
    destinations[name] = true
  end
end
walk.call(objects.deref(root[:Names])[:Dests])
links = pages.flat_map do |page|
  Array(objects.deref(page[:Annots])).filter_map do |ref|
    annotation = objects.deref(ref)
    next unless annotation[:Subtype] == :Link
    action = objects.deref(annotation[:A])
    target = annotation[:Dest]
    target ||= action[:D] if action && action[:S] == :GoTo
    next unless target
    raise "Broken PDF link #{target}" unless destinations.key?(target)
    target
  end
end
puts JSON.generate(links.tally)
