---
status: accepted
---
# Publish driver state on the event loop

Deliver events synchronously on the loop. Release the traffic table mutex before publishing because subscribers read the table. Publish a notification for large traffic updates and let readers take a snapshot. Publish switch readings before the operating mode derived from them. Subscribers joining after startup read the initial state directly.

Use a generation and state in the same promise word so cancellation and completion have a single winner. Keep a periodic timer's slot while its action runs. Process only work due when a sweep starts so an action rearming itself cannot monopolize the loop.

Boot in two phases. Prepare the infrastructure and subscriptions for all components before starting any publisher. A posted task owns the message captured by pointer. Driver state is fresh for five seconds after a successful poll so a single missed poll does not discard it. Start an expander pulse timer at the direction write, even if its acknowledgement is lost.

Pin the loop to core 0. Run submitted actions in order. Complete a promise immediately, leave it pending, or notify its error listener. A task may register more work during delivery.
